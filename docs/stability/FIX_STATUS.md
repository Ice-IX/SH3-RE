# Stage 2 fix status (category A)

One row per entry of [STABILITY_FIXES.md](STABILITY_FIXES.md) (and the GW-* save bugs of GROUNDWORK.md section 4) that the fix rounds touched. "fixed" may be partial: the note says which part. Source: the round reports of 2026-11-27 (seven module agents P1-P7 and the cross-module pass PX; round 2 after the rules were relaxed: R1-R4) plus the lead's own batches and decisions. Every fix is gated by `[Stability] Enabled`. The category B round (agents B1-B6, the same day) fixed the category A parts of some category B entries without a switch: rows marked "(A part)"; the B fixes themselves are in GAMEPLAY_FIXES.md.

moved to category B: 3, needs evidence (diagnostic where noted): 3, fixed: 433, kept as is: 1, not a bug: 1, needs a save-format change: 1, not fixed: 1

| ID | Status | By | Note |
|---|---|---|---|
| COL-01 | fixed | P7 | SH3Collisions/ColisionableObject.cpp:1065,1075,1083 (+ SH3ZonesCtrl.cpp FindNearest) case 0x50: no body -> message skipped (true); no zones -> the no-zone path; missing shooter/AmmoDamageInfo -> replayed with g_DefaultAm |
| COL-02 | fixed | P7 | (extra) SH3Collisions/SH3ColManager.cpp:1091 Explode's area loop tests obj->geometry before reading its radius |
| COL-03 | fixed | P7 | SH3Collisions/Explossive.cpp:196 deferred RemoveChild(obj, true, true); m_pOwner (existing TRuntime member, only used by Explode's FindCtl) cleared as the "spent" flag, so Explode returns false for a second hit before th |
| COL-04 | fixed | P7 | SH3Collisions/DamageMessages.cpp:216 read mode: records with a negative start or an index >= GetZoneCount() are read into a scratch int (stream stays in step; stops on a stream error) |
| COL-05 | fixed | P7 | SH3Collisions/DamageEffects.cpp:846 for n >= 256 with (n & 0xFF) < 128 the state buffer gets 128 states (Flood's writes up to byte 383 stay inside); m_nStates (wire count) reset to (unsigned char)n |
| COL-06 | fixed | P7 | SH3Collisions/DamageMessages.cpp:142 read mode: a received count larger than the allocated one keeps the local m_nStates and reads the surplus states into a scratch byte |
| COL-07 | fixed | P7 | SH3Collisions/DamageEffects.cpp:529,695 + DamageMessages.cpp:197 the start-up test (zones controller present and g_pZonesProps) is done inline before Action(0); when it fails the callers return (OnReceive true, HandleMes |
| COL-08 | fixed | P7 | (part) SH3Collisions/SH3CollisionEffects.cpp:257 OnCollision returns false without g_pZonesProps (no null+0x44 read) |
| COL-09 | fixed | P7 | SH3Collisions/SH3ZonesCtrl.cpp:542,545,641-651 the collector counts always but stores 64 per kind; Load's text: name %.100s, loops clamped to 64, a number is appended only while it fits (room kept for the tail). sprintf  |
| COL-10 | fixed | P7 | SH3Collisions/SH3ZonesCtrl.cpp:145 the bad box is reported as &m_pBoxes[i] |
| COL-11 | fixed | P7 | SH3Collisions/SH3ZonesProps.cpp:402,408,448 FloodingTime 0 / HitPoints 0 give FLT_MAX instead of inf; Father < -1 -> -1 with the existing log line |
| COL-12 | fixed | R1 | SH3Collisions/ShipDamageState.cpp:278-286 (new ~CShipDamageState, m_pRegistry) + ColisionableObject.h/.cpp (live-registry set ColTrackHitListeners / ColHitListenersAlive): unregisters from the hit listeners when the cont |
| COL-15 | fixed | P7 | SH3Collisions/ShipDamageState.cpp:224,247 HasFloodIn/HasDamageOn return false (with the existing trace text) for an unknown compartment (id -1) |
| COL-16 | fixed | P7 | SH3Collisions/ColisionableObject.cpp:820 CHitListeners::OnHit iterates a copy of the vector |
| COL-17 | fixed | P7 | SH3Collisions/SH3ColManager.cpp:1150-1231 Action's grounding and pair loops take the next node before the listener calls; the inner pair loop stops once ship a's node is unlinked. Two uninitialised locals (stabNext, stab |
| COL-18 | fixed | P7 | SH3Collisions/StaticObject.cpp:316,350 the overflow test (same log line, goto done) runs before each cell's writes; a cell size <= 0 leaves the grid empty (all grid users bound-check width/height) |
| COL-19 | fixed | P7 | SH3Collisions/Explossive.cpp:148,195 push skipped without a parent; RemoveObject only when the static object's grid exists |
| COL-20 | fixed | P7 | SH3Collisions/RestrictMovement.cpp:116,163,171 stepping only for step > 1e-4 (else just the final Push); return without the needed geometry (Radius 0 / model mesh) or parent. Not done: holding m_pModel through an sAutoPo |
| COL-21 | fixed | P7 | SH3Collisions/SinkingEffects.cpp:160 no debris spawn when the walk ran off the list (d == NULL) |
| COL-22 | fixed | P7 | SH3Collisions/SH3ColManager.cpp:1008 the terrain branch clears s_RayHit.m_pHit |
| COL-25 | fixed | P7 | EnvSim/VisualDamage.cpp:123 OnHit returns false before the first Action (no decal) or for a target mesh without geometry/normals/face indices/face planes (include: comment lines 2-3 merged) |
| COL-26 | fixed | P7 | EnvSim/VisualDamage.cpp:186 no new decal once the material index would reach 255 or the decal vertices + texcoord offset would pass 32767 (the unsigned short nVerts wrap for > 65535 used vertices of one hit is not covere |
| COL-27 | fixed | P7 | EnvSim/SEnvMgr.cpp:2549-2550,2657-2679 client branch: m_pRain/m_pClouds tested (also the time-scale lines), received cloud indices clamped 0..2, fog indices 0..FOG_WEATHER_TYPES-1 |
| COL-28 | fixed | P7 | EnvSim/SEnvMgr.cpp:1994-2081 the three message constructors set m_pMgr = 0 (with the fixes on), OnReceive returns true at once without a manager; GetMultiplayerMaster() tested before GetMode() |
| COL-30 | fixed | P7 | EnvSim/Rain.cpp:169,213,233 m_nDrops clamped to 0..RAIN_MAXDROPS before Action's loop and BeforeRender's count; m_fHeight at least 0.001 (HalfHeight 0) |
| COL-50 | fixed | P7 | SH3Controllers/BirdCtrl.cpp:488 a NULL followed unit counts as lost |
| COL-51 | fixed | P7 | SH3Controllers/BirdCtrl.cpp:70,354 the origin shift skips NULL birds; the constructor zeroes m_pBirdObj[] |
| COL-52 | fixed | P7 | SH3Controllers/BirdCtrl.cpp:366 the copy ctor sets m_bInit = false, zeroes the bird/sound/unit pointers and the mode fields, and sets m_Tr's rotation as the main ctor |
| COL-53 | fixed | P7 | SH3Controllers/BirdCtrl.cpp:168,266,292,401 Action returns (flock inactive) without g_pBirdRoot or a player unit; FindBirdGroup returns not-found without the grid/player; FindBirdUnit returns false without player or cont |
| COL-54 | fixed | P7 | anim/Anim.cpp:203 *playing = a && a->m_pNodes |
| COL-55 | fixed | P7 | anim/Anim.cpp:120,121 type 5/6 records on a node without geometry are skipped (continue), as unknown types |
| COL-56 | fixed | P7 | EffectManagers/InteriorEffectsManager.cpp:148,151 s_pPlaying is assigned only after the parent test |
| COL-58 | fixed | P7 | EffectManagers/InteriorEffectsManager.cpp:107,114 category < 1 rejected (same warning); NULL objects skipped; at most MAX_INTERIOR_EFFECTS collected |
| COL-59 | fixed | P7 | Particles/FastParticleGenerator.cpp:535 a description with MaxParticles <= 0 emits nothing (no expiry/spawn on index -1) |
| COL-61 | fixed | P7 | SH3Controllers/SensorData.cpp:412 the copy ctor copies m_nSensorType (note: if stock interiors clone stations, the keep/remove decision becomes deterministic instead of garbage-driven; see the COL-60 note) |
| COL-62 | fixed | P7 | SH3Controllers/SensorData.cpp:22,238,327 SweepPeriod <= 0 (or NaN) gives step 0 in Rotate and no RotateToTarget sweep; WrapAngle folds /r/ > 720 (and inf/NaN -> 0) before its loops (no fmod import); identical for /r/ <=  |
| COL-63 | fixed | P7 | SH3Controllers/RadarView.cpp:201 copy ctor: m_nRangeSteps copied, m_nProfile/m_pProfile zeroed |
| COL-64 | fixed | P7 | SH3Controllers/RadarView.cpp:220 + RadarView.h:60,74 Update returns (contacts cleared) without ranges/profile; NextRange does nothing without ranges; InRange returns 0 without a valid range. HEADER EDIT: RadarView.h is i |
| COL-65 | fixed | P7 | SH3Controllers/RadarView.cpp:153 AddContact increments only while < 10 |
| COL-66 | fixed | P7 | Particles/ParticleGenerator.cpp:497,503 the report sprintfs use %.150s / %.16s; the object loop reports its own description (m_pObjectParticles[i]) (each statement moved onto its first line; the second line is now a comm |
| COL-68 | fixed | P7 | Particles/FastParticleGenerator.cpp:622,730,733,864 + ParticleGenerator.cpp:408,477,480 a NULL m_pOwner counts as "not hidden"; a parentless generator ends through the deferred flags (_unk_0xae /= 0x18) and its NoDeleteC |
| COL-69 | fixed | P7 | Particles/ParticleGenerator.cpp:317,320 x clamped to [0, 2^22] before FtoB (count >= 5 then, or MaxParticles); a failed pool allocation gets a one-element pool and stops the generator |
| COL-70 | fixed | P7 | property/property.cpp:157,269,302 CProperty::Load tests n > size - 4 (no wrap); CArrayProp passes min(record size, bytes left); CAllocListProp's count stops at a record whose size runs past the end (include merged onto l |
| COL-71 | fixed | P7 | property/property.cpp:389 CStrProp::LoadValue: an empty value stores "" (if m_nSize) and returns |
| COL-72 | fixed | P7 | (name part) property/property.cpp:661 an unterminated name in the copied reference block is cut at the block's last byte. Not done: the leak of never-resolved binds (needs a clean-up in Kernel's sRuntimeInstance/bind-lis |
| COL-73 | fixed | P7 | SH3Controllers/MeshAnimation.cpp:13,58 Action returns before the private copy when the source lacks faces/vertices/normals; ComputeNormals returns without normals/faces/face indices |
| COL-74 | fixed | P7 | SH3Controllers/Caustics.cpp:44,45,47 the class ctor keeps m_pData NULL (caustics off) for a file < 18 bytes, a failed read, no image, or an image that is not 8-bit (format 1/3) of at least 512x256; the stock file passes |
| COL-75 | fixed | P7 | (A part) SH3Controllers/Flag.cpp:89,90 the root flag geometry is registered whenever g_pFlagGeom is NULL (outside the draw-list block); the shared step needs g_pFlagGeom. One root only, as the original (the second-model  |
| COL-76 | fixed | P7 | SH3Controllers/FadeObject.cpp:46 a parentless object is deleted through the deferred flags (_unk_0xae /= 0x18), not inside its own RCL loop |
| COL-77 | fixed | P7 | (A part) SH3Controllers/WaterInteraction.cpp:38,57,60 return without a parent; no clone work when Clone() returns NULL; without a kind-9 ancestor the clone goes under the object's own parent. The Depth consistency part i |
| COL-78 | fixed | P7 | (A part) SH3Controllers/WaterReflection.cpp:69,71 the frustum walk stops at NULL and "no sector" counts as visible. The stage-2 texture part is B (not touched) |
| COL-79 | fixed | P7 | (SH3Controllers part) AimCannon.cpp:41 (no parent / barrel controller), GenControl.cpp:91 (GenHeightControl: no parent->parent), CityLights.cpp:42,46 (no owner / owner parent; Night == Day gives a step via FLT_MAX instea |
| COL-80 | fixed | P7 | EffectManagers/InteriorSMProxy.cpp:88 CompName: bounded copy (StabCopy, 63 chars), NULL args -> "" |
| COL-81 | fixed | P7 | SH3Controllers/Label.cpp:86 the new LabelEntry is named after m_szLabel (EngAlloc'd copy, freed by ~sRuntimeInstance), so the cache is found (the only caller passes m_szLabel) |
| COL-82 | fixed | P7 | SH3Controllers/Focusable3DObj.cpp:83 a character mismatch is allowed only between ' ' and '_' |
| COL-84 | fixed | P7 | anim/Anim.cpp:286 SetSpeed's "all" form tests animName |
| COL-86 | moved to category B | P7 | testing m_fTarget != -1 changes behaviour in stock: RotateToRest sets m_fTarget = m_fRest, and m_fRest is exactly 0 for a lookout whose rest heading is straight ahead (ToRadAngles of an unrotated chain); the original the |
| COL-87 | fixed | R1 | SH3Controllers/GenControl.h (m_bRangeSet/m_fRange/m_pSavedGen[6], ResetStab in both ctors), GenControl.cpp GenSpeedControl::Action (StabOn branch): Max keeps its property value (range in m_fRange, reduced the same way as |
| COL-88 | fixed | R1 | (FollowParent, UnitMark parts) SH3Controllers/FollowParent.h/.cpp (m_fRad[3]: radians go there, Default keeps degrees; STAB_SEL picks m_fDefault+3 with the fixes off), UnitMark.h/.cpp (m_fDepthW/m_fXDimW/m_fYDimW, Before -- not done: (ParticleGenerator part) Particles/ParticleGenerator.cpp is not in |
| COL-90 | fixed | P7 | (part) SH3Controllers/FadeObject.cpp:40,60 the fade ends when the left time is not > 0 (Time <= 0, or exactly 0); no 0/0 factor. Not done: the +0xB1 bit-0 save/restore: restoring it per frame would change how the childre |
| COL-92 | fixed | P7 | SH3Controllers/ShellCounter.cpp:57 a shell that did not increment the counter clears m_nUnitId (an existing member read only by the destructor's decrement test), so it is not decremented; no new member |
| COL-94 | fixed | P7 | BezierWaypoint/BezierWaypoint.cpp:147,177 SetLink/ClearLink clear m_pNext and m_bComputed (the next UpdateBezier resolves the new link). The sAutoPointer option is not done (member change) |
| COL-95 | moved to category B | R1 | GWX's searchlights use many different parameter sets (Search_Lights2.dat / Search_Lights.dat / NSHs.dat / ALAS_USNKShip.dat: Range 100..500, A 4 or 5, B 1 or 1.2; e.g. 200/5/1, 280/5/1, 200/4/1.2, 500/4/1.2), so one ramp |
| COL-96 | fixed | P7, B5 | (A part) anim/ExtAnim.cpp:268,313 NULL AnimList entries / names (P7); the ExtAnimLink links now hold an sAutoPointer to their controller and skip dead ones (B5). The empty-range part is category B (FixExtAnimEmptyRange) |
| COL-97 | fixed | P7 | anim/Anim.cpp:33,83 Load: a block < 5 bytes or without a terminated name gets an empty name (inline scan, no memchr import); Play's record walk ends at a record whose name runs past the block |
| COL-98 | fixed | P7 | Particles/FastParticleGenerator.cpp:852 c[44][4] zeroed before it is filled |
| COL-99 | fixed | P7 | SH3Controllers/Dial.cpp:55,112,132 Setup returns false (dial inactive) for a Type outside 0..63 (the table is CGuiDials::m_values[64], Menu/Gui/GuiDials.h:15); GetValue/SetAngle use t = 0 (the minimum) for an empty range |
| COL-100 | fixed | P7 | BezierWaypoint/BezierWaypoint.cpp:113,126,127,132,276,278,295 zero offset: no Normalize (zero tangent); no parent: identity rotation; Load returns 0 for a block < 24 bytes; GetEventCoef/GetEventName return 0/NULL for an  |
| GA-05 | fixed | P1 | (part 1) PageTorpedo.cpp:870,882 FormatReloadTime / SetSlotText: row texts cut to the 50-byte row (formatted in a local first) |
| GA-06 | fixed | P1 | PageTorpedo.cpp:970 Action skips the room update while m_848 is NULL (the m_8c4 == 12 'no configuration' part not applied: the original reads past the table without faulting, a guard would change that mod case) |
| GA-07 | fixed | P1 | PageTorpedo.cpp:1813 CTorpedoNet::Serialize: slot types outside -1..13 -> -1 (empty, as the academy reset), the eight counts clamped to the page tables (m_c4 12/23/4, m_d0 17, m_d4 2, m_dc 4, m_e0 2, m_e4 6) |
| GA-08 | fixed | P1 | PageRecognitionManual.cpp:487 LastUnit mode 0 returns -1 when entry 0 is not a warship (no m_items[-1]) |
| GA-09 | fixed | R3 | Mission/MisContacts.cpp:683 + SH3/Pages/PageLayout.cpp (OpenCrewMenu / CloseCrewMenu) new global g_stabCrewPromptContact (defined in MisContacts.cpp) set when the prompt opens, cleared by ~sUnitContact when that contact  |
| GA-10 | fixed | PX | SH3/Pages/PageNetSync.cpp:44 Refresh: STAB_DO(m_id.SetNil()) after ReleaseID (SetNil is the in-class noinline body sh3.exe already has) |
| GA-11 | fixed | P1 | PageNetSync.cpp:231,241 IsOutOfRangeA / B return "in range" without g_pOwnContact (or its m_114) |
| GA-12 | fixed | P1 | PageNetGameSettings.cpp:72,123,134 the mission path is built only when it fits path[] (UpdateMission keeps the old text; OK shows the start-error box); m_45 terminated after the strncpy. The unterminated 64-byte type-1 l |
| GA-13 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| GA-14 | fixed | PX | SH3/Pages/MenuUtils.cpp:643 GetCompassName: STAB_DO(if (heading < -1e7f) heading = 0) before the while (fmodf not imported; at most ~27800 iterations remain; NaN and positive values untouched as before) |
| GA-15 | fixed | P1 | (part) PageNetSync.cpp:54,123 m_view tested (DrawLines, SaveScrollOrigin) |
| GA-16 | fixed | P1 | PageTorpedo.cpp:1772 Refresh clears m_6f4 after the drop message (the drop handler breaks before clearing it) |
| GA-17 | fixed | PX | SH3/Pages/PageInterior.cpp:98 OnClose: STAB_DO(m_screen = 0; m_screenTex = 0; m_screenObj = 0) (no Release; OnClose is only called by the mission-end loop at Game.cpp:501, and ResetAlpha rebinds the screens on every reop |
| GB-01 | fixed | P1 | PageNetSession.cpp:664 type 2 boat name read into a 256-byte local and cut to the 16-byte m_10 |
| GB-02 | fixed | P1 | PageNetLobby.cpp:278-279 FormatRow clamps m_198 (0..3) and m_gameType (0..1) before the table lookups |
| GB-03 | fixed | P1 | (option bytes) Game.cpp:2239 CNetSettings::Serialize clamps m_40[0] to 0..3 and m_40[1] / m_40[4] to 0..1 (UpdateInfo tables, LoadDefaultSettings' s_szDifficulty) |
| GB-04 | fixed | P1 | PageNetSession.cpp:525,699,799 SendSettings/boat-list/Action return when GetLocalPlayer() is NULL |
| GB-05 | fixed | P1 | PageNetResults.cpp:98,100,128, PageNetClassament.cpp:73,100 Compare/FormatRow: NULL state or player -> "?" row / NULL sorts first |
| GB-06 | fixed | P1 | PageNetResults.cpp:168, PageNetClassament.cpp:140 Fill clears m_rows with m_entries, so ResetAlpha's Sort runs on no stale row pointers (Rebuild refills and applies m_sortCol) |
| GB-07 | fixed | R4 | SH3/Pages/PageNetSession.cpp Action (~843), StartGame (~489, ~503), ResetAlpha (~633), ctor; PageNetSession.h new member `bool m_startFailed` (+0xb42, inside the 0xb44 object's padding). Settled from Multiplayer's source |
| GB-08 | fixed | PX | game/gameinfo.cpp:4527 SetCrewConfig: STAB_RET((unsigned)g_CampaignMode > 3) before the switch (no default label inside a STAB_DO: a case label in the if-block would bypass StabOn) |
| GB-09 | fixed | P1 | PageNetLobby.cpp:175 Action returns after Open(m_escPage) when there is no state |
| GB-10 | fixed | P1 | PageAttackMap.cpp:51,136,210, PageNavigationMap.cpp:58,124,242 ResetAlpha / Message / Action do nothing with the map when GetMapView returned NULL (the attack map's marker toggle still works) |
| GB-11 | not fixed | R4 | the leaked world-0 slots are load-bearing: CGameSettingsMessage carries m_To (id + machine) on the wire (SH3/Pages/PageNetSession.cpp Serialize ~650) and the receiver delivers to ITS object with that id (MessageNet/Messa |
| GB-13 | fixed | P1 | PageNetMain.cpp:136,142,150 a failed Ubi.com connect sets m_shutdown again (Back then shuts the session down and frees the listener); a successful retry clears it; GB-14 (part) PageNetMain.cpp:126,170,187 the master test |
| GB-14 | fixed | P1 | / GB-15 PageNetFinal.cpp:72,84,86 (master tested as below; item 0x54000001 tested), PageIngameOptions.cpp:63,64,82 (master; the two check boxes) (stabcc IDENTICAL, numstat 4/4 each) |
| GB-15 | fixed | P1 | PageSettingsMenu.cpp:24,26,28,41,46,51,54,79,90; PageSettings.cpp:49,67,74-76; PageNetLogin.cpp:21-22; PageNetSessionSettings.cpp:59,87; PageRadioMessages.cpp:141,156,174 (with the net pages above) |
| GB-16 | fixed | P1 | PageNetLobby.cpp:212 join looks the selected session up by key among the state's live sessions |
| GB-17 | fixed | P1 | PageUZO.cpp:43,62 g_pSubWeapon tested in ResetAlpha; Action re-reads the selection's wetness pointer every frame |
| GB-18 | fixed | P1 | PageHelp.cpp:202 LoadHelp ends with ShowSection(0) so the text item never keeps a freed section (ResetAlpha shows section 0 anyway) |
| GC-03 | fixed | P7 | SH3Controllers/RayTracedHalo.cpp:35 + RayTracedHalo.h:24 the ctor zeroes m_pLight/m_n50; the copy ctor zeroes m_pLight/m_n48/m_b4C/m_n50 and copies m_pSea. HEADER EDIT (RayTracedHalo.h is included only by RayTracedHalo.c |
| GC-05 | fixed | P7 | EnvSim/GeneratorControl.cpp:231 FastGenSpeedControl counts i for a stopped fast generator too (identical when all share the same stopped state); include: comment lines 2-3 merged |
| GC-07 | fixed | P7 | EnvSim/SEnvMgr.cpp:1403,1473,1564,1572,1608-1628 UpdateSun returns false for a geometry-less "Sun"; UpdateMoonPhase needs a geometry with >= 4 texcoords; UpdateWaves uses 1.0 without Clouds; FillWeatherMsg skips the rain |
| GC-08 | fixed | P7 | EnvSim/SEnvMgr.cpp:1376-1377 UpdateTime's catch-up loop: when an addition does not move m_fLastUpdate (UpdateTime <= 0 or below an ulp), m_fLastUpdate = m_fTime + 1; identical arithmetic otherwise (line 1377 is now a com |
| GC-09 | fixed | P7 | EnvSim/SEnvMgr.cpp:1170,1174,1186,1188 FindSkyTextures/FindSkyEntries: hi clamped to 12 (lo <= hi follows), t = 0 for a zero denominator |
| GC-10 | fixed | P7 | EnvSim/Sky.cpp:120 BeforeRender returns false (sky not drawn by that camera) for a missing texture or one narrower than 128 px / zero height |
| GC-11 | fixed | P7 | EnvSim/EnvColors.cpp:120,146,169,182 GetFloat/GetColor return 0 with no weather types; GetFloatAt/GetColorAt return 0 for a type without colours (include: comment lines 3-4 merged to free line 4) |
| GC-12 | fixed | R1 | EnvSim copy constructors moved out of line (headers now only declare them) and, with the fixes on, copy the properties and reset the runtime members; the original path (fixes off) copies nothing as before: Clouds.cpp (pr |
| GC-13 | fixed | P7 | SH3Controllers/ShiftTexture.h:22 the copy ctor copies m_nTexUnit. HEADER EDIT (ShiftTexture.h is included only by ShiftTexture.cpp, which includes Stability.h first: comment lines 1-2 merged) |
| GC-14 | not a bug | R1 | the described difference does not exist: the success path also leaves m_bSkip set (EnvSim/ShipWakeRender.cpp:156) and AfterRender (:271-281) returns without restoring in both paths, as in the original (STABILITY_FIXES ve |
| GD-01 | fixed | P5 | camera/CameraBehavior/FollowPath.cpp:44 ~CFollowPath also removes CameraTarget# from its parent (RemoveChild later+del: deferred to the parent's Action, drops the parent's reference) so the target, its FollowPath and mon |
| GD-02 | fixed | P5 | camera/CameraBehavior/FollowPath.cpp:143-144 the CFollowPathMsgMonitor is created only when the target object has none yet |
| GD-04 | fixed | P5 | camera/CameraBehavior/FollowPath.cpp:183,194 tangent length floored at 1e-6 (no inf step / NaN m_fT) |
| GD-05 | fixed | P5 | camera/CameraBehavior/ReportCamera.h:35 copy constructor initialises every member (own sMaterial(0xFE,...) like CReportMaterial, EngAlloc copy of EscapeEventName, run state zeroed, flags/owner copied); ReportCamera.h is  |
| GD-06 | fixed | P5 | camera/CameraBehavior/ReportCamera.cpp:99 NULL EscapeEventName not strcmp'd |
| GD-07 | fixed | P5 | camera/CameraBehavior/FollowPathMonitor.cpp:22,34 Freeze/GoNow only when m_pFP is still the object's FollowPath or its target path (needed now that GD-01 really frees the target path). Caveat: an object with several Foll |
| GD-09 | fixed | R2 | camera/CameraBehavior/ShocksCollision.cpp / .h: lifetime through the engine's sAutoPointer (Kernel Runtime.cpp:459-482). A target's ~sRefTarget clears the pointer, or sends the notice, before the target's controllers die |
| GD-10 | fixed | P5 | camera/CameraBehavior/Spherical.cpp:84 guard is `!obj->parent` (no NULL->geometry read; a parent without geometry still runs, as today) |
| GD-11 | fixed | P5 | camera/CameraBehavior/AxisRotation.cpp:188,279 Axe clamped to 0..2 (m_nAxe is unsigned: `> 2`) in Action and Reset |
| GD-14 | fixed | P5 | camera/CameraBehavior/Optical.cpp:163 E01F: a zoom <= 0 / NaN becomes 1.0 (no [Min,Max] clamp and no m_bActive test: both could change stock views) |
| GD-15 | fixed | P5 | camera/CameraBehavior/CommandForward.cpp:73 recursion depth limit 8 (function-local static in the STAB build only; DLL) |
| GD-16 | fixed | P5 | camera/CameraBehavior/FreeMove.cpp:100 reference object without geometry: height term 0 (m_pRef lifetime part SKIPPED: needs a new member) |
| GD-17 | fixed | P6 | Menu/NavMap.cpp:1046 DrawGrid returns for range < 1 (or NaN); :1488 PixPerUnit <= 0 -> 1; :1513 a zoom level whose atol is < 1 -> 1 (instead of skipping the entry: keeps the level count / InitialZoom indexes) |
| GD-18 | fixed | P6 | Menu/NavMap.cpp:2023 n clamped to 6 once, before the fan and the later reads |
| GD-19 | fixed | P6 | Menu/NavMap.cpp:955 (DrawSymbol: no highlight without material 5), :1001 (DrawMarker), :1020 (DrawScale), :1662 (AddMask), :1676 (DrawRuler): material and texture tested, the element skipped |
| GD-20 | fixed | B3 | (A part) Menu/MapGrid.cpp: the grid-number text buffers of every AppendSub_* are 16 bytes (were 5 or 8; unconditional); the table reads are clamped under the category B switch FixGridSquareNumbers |
| GD-21 | fixed | P6 | (partial) movietex/movietex.cpp:208 the Bink frame buffer is allocated W*H*8 (the texture is at most W x 2H), so the full-texture upload no longer reads past it. NOT done: the row-pitch mismatch (skewed rows, no fault) a |
| GD-24 | fixed | R2 | camera/CameraBehavior/Springs.cpp:150,174 / Springs.h:46: CRotSpring has a new sAutoPointer m_TargetRef. It is assigned with every 0xCE48E007, and an Assign of 0 unlinks it. RestrictedRotation's m_Target uses the same pa |
| GD-25 | fixed | P5 | camera/CameraBehavior/Springs.cpp:158 RotSpring skips the frame when the target direction is zero/NaN (no NaN into the spring) |
| GE-01 | fixed | P5 | Kernel/OTLENG_dx.CPP:1357 light pushed only while nLights < 20 |
| GE-03 | fixed | P5 | Sound/SdPlaylist.cpp:199,236 Enable tests m_ppSounds; Select(-2) wraps with + n. Include block (5 lines) placed BEFORE the `#line 25` directive (+4 physical lines, allowed by the brief: no __LINE__ between it and the #li |
| GE-04 | fixed | P5 | Sound/SSource.cpp:650 SH3.sdl record longer than buf[16000]: the load ends there (no stack overflow) |
| GE-05 | fixed | R2 | Sound/SSource.cpp:228 SoundSourceCtl::Create: the WaveName append is cut to fit the 256-byte path (StabCopy). A cut name fails to open, as a missing file does. The folder copy cannot overflow (szFolder[0x100]), and CSSou |
| GE-06 | fixed | P5 | Sound/SSource.cpp:734 with no sound device (!g_bSoundOK) a failed creation marks the controller created (m_b2EC): no DirectSound retry / log line every frame (SoundSystemInit's static flag part not done: would need stati |
| GE-11 | fixed | P5 | SH3Sound/SdMenu.cpp:69 a NULL CreateSoundSource result is skipped (slot stays NULL) |
| GE-12 | fixed | P5 | SH3Sound/SdAirplane.cpp:43,55 Map returns y1 for a zero segment width; Clamp maps NaN to lo |
| GE-13 | fixed | P5 | SH3Sound/SdAmbient.cpp:267 local rain test only with a player unit (owner+0x7F8) |
| GE-15 | fixed | P5 | Sound/Mp3Stream.cpp:58,69 Fill clamps m_nPos to m_nLen; Sync refills / ends (1) when fewer than 4 valid bytes are left before the first read |
| GE-20 | fixed | P5 | Kernel/OTLENG_dx.CPP:2762-2763,2857-2858 a NULL error buffer gives "D3DXAssembleShader failed" |
| GE-21 | fixed | P5 | Kernel/OTLENG_dx.CPP:2499,2583 OptimizeIndices skipped for a batch of more than 65535 triangles |
| GE-22 | fixed | P5 | Kernel/OTLENG_dx.CPP:739 stage argument source codes > 4 map to D3DTA_CURRENT (ArgModifier index left: not checked) |
| GE-24 | fixed | PX | SH3Controllers/Caustics.cpp:47 the COL-74 guard (img NULL / type / size already tested) also rejects img->pixels == NULL (frees the file buffer and the image; no caustics as before) |
| GE-25 | kept as is | lead | kept as is: the fix would make most 16-bit TGA textures transparent (sTexture::Load also reads them through gliReadTGA); GAMEPLAY_FIXES.md |
| GE-27 | fixed | P5 | Kernel/Math.cpp:316 COLORBYTE: NaN -> 0 |
| GE-28 | fixed | P5 | Kernel/Math.cpp:592 (MatrixToQuat sqrt argument >= 0), :428 (PointProjectionOnLine returns 0 for a == b). NOT done: FastNormalize's else branch (writing a default would replace the "previous direction" callers get today; |
| K-ComputeNormals | fixed | P5 | Kernel/Object.cpp:176,185 the vertex-normal sum and normalise passes need `normals` |
| K-Controllers | fixed | B6 | (A part) Kernel/Kernel.cpp:50 FaInvScale: no NaN-to-short conversion (undefined behaviour), nothing visible changes; parts 1 and 4 are category B (FixKernelControllers), part 3 (two-sub-controller Transform3D path) not done |
| K-SetRenderTarget | fixed | P5 | Kernel/OTLENG_dx.CPP:2290,2295 return for t / t->data NULL; the kind-6 branch needs d->tex |
| K-TMAP | fixed | P5 | Kernel/Load.cpp:763,765 set index k >= 0 && k < 4 (else skipped as today); a set past the chunk ends the extra blocks |
| K-gliReadTGA | fixed | P5 | Kernel/TEXMGR_dx.CPP:211 palette index clamped to cmapEntries - 1. PARTIAL: the header / RLE bounds against the buffer size need gliReadTGA(char *) to take a size (declaration change in Kernel.h / tga.h, not allowed); ov |
| K-CreateDrawList16 | fixed | R1 | Kernel/OTLENG_dx.CPP sGeometry::CreateDrawList (:2458-2480, :2517, :2628-2647), DrawBatch (:795), KernelImpl_D3D.h sDrawList::rebased (new member, internal struct). With the fixes on: indices collected as ints, dedupe ta |
| KRN-01 | fixed | P5 | Kernel/OTLENG_dx.CPP:517,586 PrimVB released only when set; :605 dl->vb released and cleared; :814 BeginPrimitives without PrimVB writes into a scratch block (STAB-only static, 0x4000 vertices) and draws nothing; :826 Fl |
| KRN-02 | fixed | P5 | Kernel/Load.cpp:319 NewTexture 0: pendingTex cleared, break |
| KRN-03 | fixed | P5 | Kernel/Object.cpp:79 copy constructor copies numTexCoords * 8 |
| KRN-04 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| KRN-05 | fixed | P5 | Kernel/Load.cpp:186 (material IDs must lie in the chunk: the in-place pointer write), :209 (sector IDs bounded by the chunk), :652 (sObject::Load copies n = min(count, numVertices) colours), :710/:716 (sGeometry::Load re |
| KRN-06 | fixed | P5 | Kernel/Load.cpp:544 sub-object Create() 0: return 0 |
| KRN-07 | fixed | P5 | Kernel/OTLENG_dx.CPP:620-621 (reset: CreateVertexBuffer / Lock checked, vb 0 on failure), :2607-2614 (CreateDrawList: vb / ib Lock only when created), :2655 (UpdateDrawList: no vb -> return), :3011 (point-sprite UpdateDr |
| KRN-08 | fixed | P5 | Kernel/Kernel.cpp:302,304 the key search stops at key 0; t = 0 at/before key 0's time, 1 for a zero span (no 0/0); strictly increasing tracks unchanged |
| KRN-09 | fixed | P5 | Kernel/Kernel.cpp:380,414,473,551,602 (Reset of float/byte/vector/quat/RGBA: no keys -> nothing), :514 (quat cache no longer -4 floats for 0 keys), :551 (quat with 1 key: QuatToMatrix of key 0, no cache/key-1 use; with f |
| KRN-10 | fixed | P5 | Kernel/Object.cpp:19 EngAlloc: no _msize(NULL) when malloc fails (returns NULL). PARTIAL: size 0 still returns NULL (a 1-byte block would change callers that test the pointer; KRN-09 is handled at its sites) |
| KRN-12 | fixed | P5 | Utils/Geometry.cpp:528 IntersectSphereMesh returns false for a geometry without faceIndices or vertices (numFaces kept: the entry's safer variant) |
| KRN-13 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| KRN-14 | fixed | P5 | Kernel/cServer/cServer.cpp:218 an empty chunk frees and clears `data` (still dispatched: begin/end chunks reach Answer) + Kernel/Load.cpp:117 Answer returns 0 for cmd != 0 without data (cmd 0 subcases 0/1 do not read it, |
| KRN-20 | fixed | P5 | FileManager/IniFile.cpp:633 FindSection walks the colliding hash entries and returns the section with that exact name, else 0 (FindEntry/DeleteSection checked: DeleteSection already compares the pointer) |
| KRN-21 | fixed | PX | FileManager/IniFile.cpp:624 FindSection successor shortcut: STAB_SEL(s->name && !strcmp(...), !strcmp(...)) (guard only; the DeleteSection unlink not done) |
| KRN-22 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| KRN-23 | fixed | P5 | FileManager/BigFile.cpp:221 FindFile also compares the entry's normalised name (a colliding name is "not found" instead of another file; the map type is unchanged: no declaration changes) |
| KRN-30 | moved to category B | lead | category B with a default-off switch (FixStateMachineVarBetween): no stock effect, mods may rely on the old meaning; GAMEPLAY_FIXES.md |
| KRN-32 | fixed | P5 | Utils/CString.cpp:81 CString(NULL) gives "" (operator=(const char *) already tests NULL; operator=(CString) copies m_nSize bytes, safe) |
| KRN-40 | fixed | P5 | Sound/Sound.cpp:583 m_pEntry = 0 after the failure-path Remove (no second Remove / double free in ~CSSource); Duplicate / CreateBuffer(0, src) paths checked: no entry added before their failure returns |
| KRN-41 | fixed | P5 | Sound/Playlist.cpp:537 CPL_THREAD (PreloadMode 1) prepares synchronously as CPL_IMMEDIATELY (the entry's "simplest overall fix"; stock never uses mode 1) |
| KRN-42 | fixed | P5 | Sound/Playlist.cpp:112,115,141,143,705,792,808 IsLoaded/WaitLoaded return 1 for a NULL m_pSound / m_pStream; message 5 skips slot 0/-1; the Action 0x80 branch and Decode need m_pSound and m_pStream. Include block (6 line |
| KRN-43 | fixed | P5 | Sound/Playlist.cpp:537 same change (no preload thread, so no unsynchronised list access) |
| KRN-44 | fixed | P5 | SH3Sound/SdMusic.cpp:284 ~SdMusic waits until the loader thread is done (no 3 s cut-off); with KRN-46 the thread's last write is m_bLoaded Second audit (A2-CPK-07): the wait has no cut-off and also ends when the loader thread has ended (its handle, kernel32 WaitForSingleObject allowed for SH3Sound); the code is at SdMusic.cpp ~279-292. |
| KRN-45 | fixed | P5 | SH3Sound/SdMusic.cpp:362,495 StartLoad returns (nothing owned) for no / out-of-range / empty state; Switch's same-track strcmp only with valid state/track indices (it then takes the normal load path) |
| KRN-46 | fixed | P5 | SH3Sound/SdMusic.cpp:474-475,506 Load stores m_bOwned before m_bLoaded; a failed CreateThread sets m_bLoaded (no endless spin). (No Interlocked: m_bLoaded is a bool member; plain stores, x86 order.) |
| KRN-50 | fixed | P5 | LipsSync/LipsSync.cpp:56 Play with set 0 dropped: speaks the phrase without the lips instead of NULL->Resize (ChangeSet already tests m_ppMorphs[0]) |
| KRN-60 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| KRN-62 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| KRN-65 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| KRN-66 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MIS-01 | fixed | P2 | MissionEngine/MissionEngine.cpp:439 EvolveRandomGroup maps an interval of exactly 0 to 1 before the division (negative values untouched) |
| MIS-02 | fixed | P2 | SimData/Units.cpp:663,710,711 ArrangeGroupUnits: cols == 0 -> 1 (negative cols do not fault, kept); the convoy `i / rows`, `i % rows` divide by 1 when rows == 0 (rows itself is unchanged, so the escort ring radius and ev |
| MIS-03 | fixed | P2 | (SimData part) SimData/RandomUnits.cpp:397 CRandomUnitGroup::Load: CommandEntry outside [0, RndUnit count) -> 0 (the size() tests in ReportRandomGroup / PickTargetGroup are sh3.exe: Mission fork) |
| MIS-04 | fixed | P2 | (SimData part) SimData/Equipment.cpp:310 CAirGroup::Load radius loop skips a squadron without platform; :304 the "air entry ... not found" message cuts the class name to 180 chars (msg[256]). MisFight users are sh3.exe ( |
| MIS-05 | fixed | P2 | Mission/MisUnitsConfig.cpp:244-286,616 RegisterUsedNames/RegisterNationNames: skip a unit/group member/RndUnit without platform, a missing country, roster classes without a linked platform (m_pNames 0). (Mission part; no |
| MIS-06 | fixed | P2 | (SimData part) Platforms.cpp:102,122 GetEquipment/GetSensor skip entries without NodeName; :448,461,511,524 SeekPlatform/SeekOrdnancePlatform return 0 for a null name; :682 a cfg without ClassName gets "" (HashName, look |
| MIS-07 | fixed | P2 | (SimData part) Mission.cpp:470,472 FindGroupByName (null name; group made from a RndGroup without GroupName), :490,503 FindUnitByName/FindUnitByNameInMission, :523 FIND_BY_NAME (all six lookups) skip nameless elements; U |
| MIS-08 | fixed | P2 | (MissionEngine part) MissionEngine/MissionEngine.cpp:502 DoInitialEvolve skips a leaderless group (null test only, no leader election) |
| MIS-09 | fixed | P2 | Mission.cpp:1226 SaveDestroyedNames writes Country only with roster+country; UnitNames.cpp:304 FillFromMissionWithOrdnance skips an unknown ordnance class |
| MIS-10 | fixed | P2 | Mission/MisEvTrigObj.cpp:170 DoUnitEntryEvent: persistent group removal calls RemoveUnit once per copied unit, then DeleteGroup if the group still exists with units (no endless loop, no read of the freed group) |
| MIS-11 | fixed | P2 | MissionEngine/MissionEngine.cpp:211,248,303,328 EvolveUnit / EvolveRandomGroupInstance stop after 2*n+2 zero/negative-time legs in one call (legs with time > 0 are not counted, so real routes are bit-identical). NOTE for |
| MIS-12 | fixed | P2 | MissionObjects.cpp:1346 CWaypointList::Load: NextWP < 0 -> 0 -- not done: (MissionEngine part) nothing needed in the engine: the load-time clamp in SimData CWaypointList::Load (SimData fork) covers MissionEngine.cpp:213/305 |
| MIS-13 | fixed | P2 | Mission/MisUnitsConfig.cpp:145 GetUnitTexture: negative CargoExt treated as out of range (return 0) |
| MIS-14 | fixed | P2 | Mission/MisUnitsDestroyed.cpp:14,62 both CDestroyedUnits::Add: category outside 0..2 is listed but not tallied; Mission/MisFight.cpp:114,131 UpdateAirStrikes: units with a side outside 0..2 are left out of bases/targets/ |
| MIS-15 | fixed | P2 | Mission/MissionGenerator.cpp:815 (PickTargetGroup part) an air base without platform gets a 0 zone (IsInsideZone already skips 0) |
| MIS-16 | fixed | P2 | (SimData part) UnitNames.cpp:257 GetNextAvailableName returns 0 for a null roster (covers AddEscorts' unchecked FindUnitRoster); Mission.cpp:1117-1118 CreateRndGroupInst: leader class without roster keeps the leader's ow |
| MIS-20 | fixed | P2 | Mission/MisEvTrigObj.cpp:260 UpdateEventTriggers: m_triggers emptied before re-resolving (no growth per logic step) -- not done: (SimData part) the optional TriggersNo cap in CEvent::Load is not applied: a large TriggersNo does not fault (long loop / allocation only) and a cap would change behaviour |
| MIS-23 | fixed | P2 | Mission/MissionGenerator.cpp:755 Generate failure path frees engine and mission as the success path does |
| MIS-24 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MIS-25 | fixed | P2 | (SimData part) Platforms.cpp:844 LoadPlatforms skips a folder whose path/file would not fit 256 (this also bounds CPlatform::Load's .eqp/.sns names and the _T%02d.tga name, all built from that path); UnitsRoster.cpp:608  |
| MIS-26 | fixed | P2 | Mission/MisNet.cpp:445,487,523,541,551,554 OnReceive/OnSend of CMissLogicSaveMsg, CUnitsReportTimeISMsg, CEventsStateISMsg, C3DUnitsDataMsg: unknown ID consumed (return true), leaderless group skipped; :961,967 HandleMes |
| MIS-27 | fixed | P2 | Mission/UnitUtils.cpp:358 ShowGameMessage: bounded copy of the menu string as text (StabCopy, no format), return when GetMessageBox() is 0 |
| MIS-29 | fixed | P2 | (MissionEngine part) MissionEngine/MissionEngine.cpp:126 AdvanceTime: a failing SystemTimeToFileTime keeps m_stCurrent/date/time (prev = current) and returns. The three SimData date helpers are the SimData fork's part |
| MIS-30 | fixed | P2 | UnitNames.cpp:204 CUnitNamesMap::IsUnitInList, :214 RemoveUnit walk the equal-hash range to the entry with that name (find() is lower_bound in this STL, so a non-colliding name hits the same entry as before; entries with |
| MIS-32 | fixed | P2 | Mission/MisFight.cpp:171 UpdateAirStrikes: crew rating clamped to 0..4 for the modifier lookup |
| MIS-33 | fixed | P2 | Mission/MisFight.cpp:292-293 CreateAirStrike: dist == 0 exactly gives the offset (41000, 0) instead of NaN |
| MIS-34 | fixed | P2 | Mission/SM_Mission.cpp:59 FindContactInSector returns false without g_pContactsMgr / g_pOwnContact |
| MIS-35 | fixed | P2 | Mission/Logging.cpp:90,128 CLogbook Load/Save: the modal MessageBox per unknown entry is dropped (entry skipped as before; no log call, so no new import) |
| MIS-39 | fixed | P2 | StateMachine/StateMachine.cpp:705,727,729,735,742 TAG_STATENAME index bounds-checked; ints set to -1 before each Read so a short read gives a rejected index (the loop itself still ends on the next tag Read) |
| MIS-40 | fixed | P2 | StateMachine/StateMachine.cpp:1040,1043,667 negative state/transition rejected in AddAction and SetTransitionTarget |
| MIS-41 | fixed | P2 | StateMachine/StateMachine.cpp:74,82 ReadString keeps at most max-1 chars + NUL inside dst, skips the rest of an over-long string; no dst[-1], end-of-data keeps the last char |
| MIS-42 | fixed | P2 | StateMachine/StateMachine.cpp:544,561 Assign: StabCopy into the 256-byte static; the 41st word ends the parse (*p = 0) |
| MIS-43 | fixed | P2 | StateMachineCtl/StateMachineWrapper.cpp:373,375 reload uses argv[i] (strcmp-equal to the freed class name) as the map key |
| MIS-44 | fixed | P2 | StateMachineCtl/SMActionInst.cpp:39,144 CQueuedAnim::m_szName and wrapper m_szState copied with StabCopy (63 chars) |
| MIS-45 | fixed | P2 | StateMachineCtl/FakeActionCtl.cpp:175,177 a refused registration stores NULL in the local map; entries with a NULL action add no condition |
| MIS-46 | fixed | P2 | StateMachine/StateMachine.cpp:868 Process takes the fired transition's m_actions from the CTransition object (recovered from `cond`, which points into it) instead of the possibly stale iterator |
| MIS-47 | fixed | P2 | StateMachine/StateMachine.cpp:822 ~CStateMachineClass clears the shared handle cell and leaves it allocated (4-byte leak per destroyed class); instances then see no class (Update/Reset already test *m_ppClass) |
| MIS-48 | fixed | P2 | StateMachineCtl/StateMachineCtl.cpp:112 later frames bind the wrapper's machine to the SMActionInst when it had none |
| MIS-49 | fixed | PX | StateMachineCtl/StateMachineCtl.cpp:56 SayNumber: STAB_DO(strncpy(name, prefix, 0x40 - 6); name[0x40 - 6] = 0) STAB_ORIG(strncpy(name, prefix, 0x40)) |
| MIS-50 | fixed | P2 | StateMachineCtl/StateMachineWrapper.cpp:268, FakeActionCtl.cpp:31 key codes outside 0..255 skipped (no toggle / condition false) |
| MIS-51 | fixed | P2 | StateMachine/StateMachine.cpp:970 AddStates rejects count > 65536 (and the short-read -1 from MIS-39) |
| MIS-56 | fixed | R2 | StateMachine/StateMachine.cpp:617-628: StateMachine.dll gets its own DllMain (it had the CRT's default stub). On DLL_PROCESS_DETACH with lpReserved != NULL (process exit) it sets a static flag. The CRT calls DllMain befo |
| MIS-57 | fixed | P2 | Mission/MisContacts.cpp:391 UpdateContact: no recursive group contact when the reporter group's leader data (m_pData) is 0 |
| MIS-58 | fixed | P2 | Mission/MisContacts.cpp:532 Action: g_pHighlighted cleared when its contact is deleted (done at the delete in Action, not in Selection_OnContactRemoved: MisSelection.cpp is a TU with $L labels, see note; ForgetUnit/Remov |
| MIS-59 | fixed | P2 | Mission/MisContacts.cpp:534 Action: m_pClosest[0..4] entries equal to the expiring contact cleared before delete |
| MIS-60 | fixed | P2 | Mission/MisContacts.cpp:534 Action: the sonar-tracking slot (g_pSubWeapon->m_pGuns +0x1c) cleared when it is the expiring contact |
| MIS-63 | fixed | B3 | (A part) Mission/MisTargeting.cpp:478 CycleTarget: STAB_RETV(!c, 0) for a NULL contact in the camera cycle (no own contact, or 100 NULL GetContact results); the rest is category B (FixCameraCycleSensorOnly) |
| MIS-64 | fixed | P2 | Mission/MisTargeting.cpp:441,852 CSubTargeting::Init/Update: a unit object without sub-object list or selection holder is skipped |
| MIS-65 | fixed | P2 | Mission/CrewAI.cpp:143,2301,2440 (crew users) CSpeedTask::OnMessage/Execute and SelectAttackTarget test g_pSubWeapon->m_pCtl (gun helper) / m_pTDC |
| MIS-66 | fixed | P2 | Mission/CrewAI.cpp:1302,1313,1703,2440 SelectNearestEnemy / SelectNearestEnemyForGuns / SelectTargetInSights / SelectAttackTarget return when the game view is 0 |
| MIS-67 | fixed | PX | Mission/MisContacts.cpp:753 UpdateClosest: STAB_RET(!own) (own is the same for every contact and nothing is counted before it: equal to skipping all) |
| MIS-68 | needs evidence (diagnostic where noted) | R3 | the fix needs a central unit-deletion hook in SimData.dll (~CUnit SimData/Units.cpp:156, ~CUnitGroup :373, ~CRandomUnitGroupInst SimData/RandomUnits.cpp:480 -> CContactsManager::ForgetUnit/RemoveContact, e.g. through a c |
| MIS-69 | fixed | P2 | Mission/MisContacts.cpp:950,952 sUnitContact::Serialize read: a failed/short ReadStr gives an empty name |
| MIS-71 | fixed | R3 | Mission/MisContacts.cpp HandleMessage: an existing own contact other than the received one is freed after g_pHighlighted / g_pSelectedContact / Selection_OnContactRemoved / m_pClosest drop it (its sAutoList dtor unlinks  |
| MIS-74 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MIS-76 | fixed | P2 | Mission/MisTDC.cpp:548 SelectTube returns false when no selected tube is inside the count; :557 SetTubeMask keeps the selection for a mask without a bit below the tube count (GetTube/GetTorpedo left as they are: t == -1  |
| MIS-77 | fixed | P2 | Mission/CrewAI.cpp:211,213 Dispatch: no FindByID through a missing unit/node/parts/sub-object list; :440 FollowCourse returns without m_p128/unit; :1145-1149 CanAttack skips compartments without flooding value/node and u |
| MP-01 | fixed | P4 | Multiplayer/Replay.cpp:990 CPageRecord::Parse returns false (session marked bad) when a $-field is longer than m_sz173[0x10] / m_sz133[0x40] |
| MP-02 | fixed | P4 | (hardening only; verdict "most likely not a bug") Multiplayer/PageNetSession.cpp:580 bounded copy of the session name into r->m_szName[0x21]; the session-count bound is not needed (CLobby caps the list at 64) |
| MP-03 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MP-04 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) Second audit (A2-MP-01/02/08, A2-EXE-06): the temporaries are <file>.sh3tmp / .sh3bak (only those are cleaned), the four-file commit is all-or-nothing with rollback and crash recovery (StabRecoverSaveSet), a read-only or locked old file refuses the save, and a short .isf / a broken running log is not committed. |
| MP-05 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MP-06 | fixed | PX | (Start part) Multiplayer/PageModes.cpp:291 CPageModeB::Start: refuses the load (return false, as for a missing .sav) when <path>/<file>.isf cannot be fopen'ed; fopen/fclose already imported |
| MP-07 | fixed | P4 | Multiplayer/PageModes.cpp:299 CPageModeB::Start: only a copy error (2) of the .rsf fails the load; a missing .rsf (ConvertFile 1) no longer does (replay.tmp is never read; writer B reopens it with "ab"). Not player-visib |
| MP-09 | fixed | P4 | Multiplayer/Replay.cpp:264 CReplayMux::Write's walk stops on a failed length read, a length < 2 or a message running past the chunk |
| MP-10 | fixed | P4 | Multiplayer/PageModes.cpp:253 Sync stops its fast-forward when the head chunk's time is NaN (bit test, no _finite import); +inf behaves as before. No "no progress" test (the reader gives no chunk identity; with the MP-18 |
| MP-13 | fixed (switch, default 0) | 2026-11-27 | [Stability] FixSaveWindowMessages (changes what a save contains): MessageNet/Message.cpp holds remote messages posted inside Update and skips network reads while the save window is open (GetStat 0x1301 / 0x1300), Multiplayer/PageModes.cpp CPageModeC::Load opens and closes it; GAMEPLAY_FIXES.md#mp-13 Second audit (A2-MP-04): held messages are written into this save's .isf as well as the running log. |
| MP-14 | fixed | P4 | (partly) Multiplayer/Master.cpp:451,437 StopThread still waits 2 s (no INFINITE: page Poll callbacks run under the master mutex, so an unbounded wait could turn a slow worker into a deadlock), but on WAIT_TIMEOUT it now  |
| MP-15 | fixed | P4 | MessageNet/IDManager.cpp:205,213,237 FindObject returns 0 for a world/id outside the tables; GetMaxID 0xFFFF, GetNumIDs 0 for an invalid world |
| MP-16 | fixed | P4 | MessageNet/IDManager.cpp:188 ReleaseID ignores an out-of-range world/id and a slot not in use (next != 0xFFFE): no double release, no free-list cut, no count underflow |
| MP-17 | fixed | P4 | MessageNet/Message.cpp:517 Send drops a message whose destination machine has no stream (dest >= m_numMachines) |
| MP-18 | fixed | P4 | MessageNet/Message.cpp:712 a received packet is always parsed, also when the queue holds m_maxQueue messages (the limit still applies to Post). Deviation from the plan: NOT receiving while full (the plan) would make CPag |
| MP-19 | fixed | P4 | MessageNet/Message.cpp:704,813 Update re-entry guard: a nested Update (Post on a full queue from a handler) returns the queue size without doing anything, so Post fails as when Update cannot drain. No new member: the gua |
| MP-20 | fixed (switch, default 0) | 2026-11-27 | [Stability] FixLargeMessages (saves with such a message are not readable by the original game): MessageNet/Message.cpp StabSendLarge (extended length, length field 0x3FF + 16-bit length, own packet, up to 0xE00 bytes), readers in CMessenger::Update and Multiplayer/Replay.cpp CReplayMux::Write; the drop counter stays; GAMEPLAY_FIXES.md#mp-20 Second audit (A2-MP-03): an extended-length message always goes on the reliable stream (GameService's UDP path holds 0x400 bytes). |
| MP-21 | fixed | P4 | MessageNet/MessageNetImpl.h:23 ~CDefaultMessenger leaves the default messenger to the process exit (STAB_ORIG(delete m_p)); it only runs at MessageNet's DLL detach, after the plugins/sh3.exe statics are gone. All three T -- not done: (alternative only, not required) sh3.exe WinMain: GetDefaultMessen |
| MP-22 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MP-23 | fixed | P3 | Sensors/Sensors.cpp:811 UpdateSensors skips holders with no CUnit or no object data |
| MP-24 | fixed | P3 | Sensors/Sensors.cpp:886 Action stays uninitialised while m_pSub or m_pRootUnit is null; :364 no crew data: no efficiency update (switch on -1) |
| MP-28 | fixed | P4 | Multiplayer/PageNetSession.cpp:228,784,817,841,932 PollLobby uses code 0x1393 when the client is gone; Leave cases 7/9 test the lobby; Request5 fails (SetB(0x29b), before InitNet) without a remote lobby; Request6 tests Q |
| MP-101 | fixed | P4 | Multiplayer/Client.cpp:760,1326 OnReceive_PlayerLeft(master) only marks the client disconnected (m_bConnected = false; reason 666 parked as -666); CClient::Action disconnects after Process returns and restores 666, so th |
| MP-102 | fixed | P4 | Multiplayer/Client.cpp:1109,1234 SStartInfo::Serialize fails the stream for more than 8 players (OnStartGame then returns at its existing error test); OnStartGame's k is clamped into m_Players[8] |
| MP-103 | fixed | P4 | Multiplayer/SessionInfo.cpp:73 and Replay.cpp:601 (no declaration change, so no size parameter): before reading the player name / the save-header tag, a length byte >= the field size fails the stream (OnStartGame and CRe |
| MP-104 | fixed | P4 | Multiplayer/Client.cpp:1297 OnDeleteBarrier's read-failure path only traces (no Clear with an unread/unchecked id) |
| MP-105 | fixed | P4 | Multiplayer/Client.cpp:830 OnReceive_PlayerPing returns for an unknown id |
| MP-106 | fixed | R4 | Multiplayer/Client.cpp IsBarrierSet / StabBarrierExpired / StabBarrierDone / SetBarrier / Disconnect, new member `m_nStabWaitStart[3]` (CClient is not exported). SetBarrier records when this machine reached a barrier (Ge |
| MP-107 | fixed | R4 | Multiplayer/Client.cpp CStabClientLock in SendMessage (every library send: OnSend, barriers, start), Receive (Peek / OnData's queue reads), OnData (also its player-list read) and AddMessage; Multiplayer/Master.cpp StabMa |
| MP-108 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MP-109 | fixed | P4 | Multiplayer/FileTransfer.cpp:73,481 BuildPath returns 0 when the name has no '.' (instead of scanning before the name); OnReceive copies "" into m_Path when BuildPath fails (no file is written: fopen("") fails) |
| MP-110 | fixed | P4 | Multiplayer/FileTransfer.cpp:400 a received chunk longer than buf[0x400] or than the rest of the packet is neither read nor appended to the file |
| MP-111 | fixed | P4 | Multiplayer/FileTransfer.cpp:420,437 SetStatus ignores and OnFile returns 3 for a slot >= the slot vector's size |
| MP-112 | fixed | P4 | (type check) Multiplayer/FileTransfer.cpp:460,473 OnSend/OnReceive use the object found by m_Owner only when GetObjectType() == 0x1F6. Not applied: the ~CGSDownload part (ReleaseID of the per-file ids, CancelMessage of q |
| MP-113 | fixed | P4 | Multiplayer/LobbyLan.cpp:188 CLobbyLan's constructor sets m_nSocket = -1 before the Init/Login early returns |
| MP-114 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| MP-115 | fixed | P4 | Multiplayer/LobbyRemote.cpp:371 StartLan stops and deletes a previous helper lobby before creating the new one |
| MP-116 | fixed | P4 | Multiplayer/Client.cpp:1282 OnSetBarrier ignores a 9th source (m_nSources >= 8). Not applied: the "sender not in m_Players" test (a legit sender whose NewPlayer is not processed yet would then never release the barrier:  |
| MP-117 | fixed | P4 | (LobbyRemote part) Multiplayer/LobbyRemote.cpp:603-606,618,619 OnSession: bounded copies into rs.m_szName/Host/Version/Info/Addr/AltAddr. Not applied: Login's strncpy(m_szUser, user, 0x10) terminator (terminating would c |
| MP-118 | needs evidence (diagnostic where noted) | R4 | a cap would drop real game messages (FIX_STATUS), so none is applied. Diagnostic: Multiplayer/Client.cpp AddMessage logs the queue length at 4096, 8192, 16384, ... queued messages ("MP-118: N received game messages queue |
| MP-201 | fixed | P4 | Multiplayer/GameService/Source/GameServer.cpp:235,237 Log passes its formatted text as "%s" to Error and Print; GSTrace.cpp:91 Error logs "%s" (as Print does). Same text for names without '%' |
| MP-202 | fixed | P4 | Multiplayer/GameService/Source/GSRegistry.cpp:302 (Add refuses at 8) and GameServer.cpp:49 (TGSList::Get: i < m_nCount; every caller tests the null result) |
| MP-203 | fixed | P4 | Multiplayer/GameService/Source/GSMessage.cpp:142 ReadMsg tests "too large" / "too small" before "wait for more data" (same log lines and codes; the TCP readers Drop / the server drops the player; the UDP readers ignore a |
| MP-204 | fixed | P4 | Multiplayer/GameService/Source/GSSession.cpp:115 Pack (read) rejects (-3) a reply whose count A or B alone exceeds 8, not only the wrapping sum |
| MP-205 | fixed | P4 | Multiplayer/GameService/Source/GameLobbyLan.cpp:200,201 OnSession adds the new session first and announces it (NotifyNew) only when the list took it |
| MP-206 | fixed | R4 | Multiplayer/GameService/Source/GSSocket.cpp new CGSSocket::ConnectTimed (+ GSSocket.h declaration; a non-virtual member, no layout change), used by GameClient.cpp CGameClient::Connect (~625) with the fixes on: the freshl |
| MP-207 | fixed | P4 | Multiplayer/GameService/Source/GSSocket.cpp:243 Open sets m_hSocket = INVALID_SOCKET after closing it on a bind failure |
| MP-208 | fixed | P4 | (double report) Multiplayer/GameService/Source/GSLink.cpp:279 KeepAlive calls OnDisconnect only while still connected (Send already reported and dropped the link; its GSERR_PACK path, which does not, still gets the callb |
| SH3A-01 | fixed | P1 | MenuMovie.cpp:491,497,534,540,547,549,596,602,624,630,637,639 CountPages / CountLogPages: a message taller than the box is a page of its own (advance), runs of invalid messages skipped with a NULL test; DrawPage / DrawLo |
| SH3A-02 | fixed | P1 | CampaignUtils.cpp:576,590 SetCampaignDate: the partner station writes skipped when the lookup found none |
| SH3A-03 | fixed | P1 | Game.cpp:2230 CNetText::Serialize: read length bounded by m_text[1000], text terminated |
| SH3A-04 | fixed | P1 | NetSettings.cpp:122,123,125 FillSession: m_133 / m_173 / m_122 copied bounded (no overrun of m_194 / m_198 or past the description) |
| SH3A-05 | fixed | P1 | PageFinal.cpp:376,381 FillResults drops an objective line only if it would be written past the end of the page object (in-object spills, e.g. the stock academy exams, unchanged) |
| SH3A-06 | fixed | P1 | PageFinal.cpp:430,454 end state outside 0x4e..0x55 shows title 0x239 instead of reading past titles[8] |
| SH3A-07 | fixed | P1 | PageCareerHist.cpp:140-141 (and PagePatrolHist.cpp:167-168) emblem name: after the last '/' or '\' (whole value without either), extension cut only when 4+ characters |
| SH3A-12 | fixed | P1 | CareerUtils.cpp:351,362 InitQualificationFlags clears m_da[q] only for q in 0..8 |
| SH3A-13 | fixed | P1 | Game.cpp:1001,1009 SetupSlot: grade outside 0..8 -> 0; badge index outside 0..8 skipped -- not done: SetupSlot already fixed (SH3/Game.cpp:1001 mode clamp, :1009 part guard) |
| SH3A-14 | fixed | PX | SH3/Game.cpp:2078 AttachSlotModel: STAB_RET(!slots[index].object) before ->local.Init (slot left empty; DeleteAllSlotObjects tests object) |
| SH3A-15 | fixed | P1 | Game.cpp:1385,1391 CGame::Action tests GetMultiplayerMaster() (only these two sites; the other 30 unguarded uses remain) -- not done: CommunityPatches (CP_LOAD_ACT / [General] SkipActs): refuse to skip Multiplayer.act (the doc's cheapest full fix; without the act 32 sites dereference GetMultiplayerM |
| SH3A-16 | fixed | P1 | Main.cpp:115 WM_CLOSE with g_pGame NULL posts WM_QUIT (no call through NULL); g_Window = NULL after its delete (stabcc IDENTICAL, numstat 1/1) |
| SH3A-17 | fixed | P1 | MenuMovie.cpp:303,304,322,323,336 CMenuProgressBar: caption buffer max(0x19, strlen + 1); NULL text -> "" (no uninitialised pointer); copy ctor copies m_border |
| SH3A-18 | fixed | P1 | PageCaptainLog.cpp:118-120, PageFinal.cpp:243-245 Log_%d.cfg path built in a 0x400 local (STAB_ORIG spans the original two-line sprintf) |
| SH3A-23 | fixed | PX | SH3/Pages/PageCampaign.cpp:81-113 NewPatrol: the same (both tables tested and grown directly; career alloc max(own, patrols)+25); include on blank line 9 |
| SH3A-26 | fixed | P1 | PageCredits.cpp:85 name defaults to "DATA/Menu/credits" before the language switch (languages 0..2 overwrite it as before) |
| SH3A-27 | fixed | P1 | PageAttackMap.cpp:197 UpdateTubeNames loops to min(GetTubeCount, 6) |
| SH3A-28 | fixed | P1 | PageAwards.cpp:96 medal values < 1 no longer index in front of m_medals (the >= 6 frame range not bounded: the bitmap array's frame count is not a known member) |
| SH3A-29 | fixed | P1 | PageComMain.cpp:398,400 user.dat records terminated at their last byte before DecodeField (game-written records unchanged; they fit m_name[0x10] / m_password[0x11]) |
| SH3A-30 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| SH3A-32 | fixed | PX | SH3/Game.cpp:689 SendGameMessage: `int r; STAB_DO(r = 0)` |
| SH3A-36 | fixed | P2 | game/gameinfo.cpp:3934-3935 NbFlotilla (both copies) clamped to 8, the career page's 8 button sets (the 10-entry data tables are then safe too) |
| SH3A-37 | fixed | R3 | (c, part) SH3/Pages/PageConsole.cpp new member m_stabPushed: Refresh pops the command context only when ResetAlpha entered "Console" (only this page enters it); a second Refresh (Action's Refresh when the final page open The leaked GameConsole instance (c, first part) is unreachable: no shipped module provides the "GameConsole" runtime class (sh3.exe and StateMachineCtl.act only create it; checked 2026-11-27 against the Steam install), so ResetAlpha returns before anything is created. |
| SH3A-38 | fixed | P1 | PageBarracks.cpp:5487,5496,5501,5503,5510,5512 RecoverCrew keeps at most 25 entries in list[25] (the 26th+ overwrote the return address) |
| SH3A-40 | fixed | P1 | PageBarracks.cpp:5520 a ticked member leaves the list once m_a0 < 0 (was <= -1: fractional values looped forever; identical for integer hit points) |
| SH3A-45 | fixed | P1 | PageBarracks.cpp:4328 m_2624 = 0 in the constructor (the mission-start reset left out: it changes the loaded-save morale, as the doc says) |
| SH3A-46 | fixed | PX | game/gameinfo.cpp:943,4710 Grad clamped to 0..8 at both crew loads (LoadCrewFile, LoadCrewConfig); also covers SH3A-13's grade -- not done: (Index part) every g_OfficerFaces[] use already clamps the index locally (PageBarracks.cpp 397/417/422/5130/5192/9687); a load-time clamp adds nothing |
| SH3A-47 | fixed | B1 | (A part) SH3/Pages/PageBarracks.cpp: the hidden rows of pool list B no longer read pool records past e[120] (into pool 1 or past g_CrewPools); the visible part is category B (FixPoolListBounds) |
| SH3A-49 | fixed | P1 | PageBarracks.cpp:5573,7276 MoveToCategory(-1) returns false; DistributeRecruits skips the -1 entries of cats[] |
| SH3A-50 | fixed | R3 | SH3/Pages/PageBarracks.cpp:9548 (ResetCrewState) + :10414 (SetCampaignMode port branch) before a man is deleted the posts the original never tries get a chance (ResetCrewState: 1, 2, 8 on boats that show it, 0 after 6/7/ |
| SH3A-51 | fixed | P1 | PageBarracks.cpp:6547 FillSecondOfficer's second loop runs only when post 2 was emptied by the first move (GetSkill(slots[i]) part left: B) |
| SH3A-58 | fixed | P1 | PageBarracks.cpp:9851 (zone ids >= 200 skipped like unmapped ones), 7380 (no g_subAmmoCfg entry: tube number from 0 instead of entry 12), 9591 (touched[11] not written) |
| SH3A-60 | fixed | P1 | PageBarracks.cpp:9779 (no damage controller: UpdateCrew returns), 10465 (RefreshPage HFindByID NULL), 10683 (ResetAlpha page 0x62000000 missing), 6444 (UpdateCompartment without g_pSubWeapon / selection). Not done: SaveS |
| SH3A-61 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| SH3B-01 | fixed | P1 | PageSaveInGame.cpp:64 ScanDir stops at 50 names and skips base names of 256+ characters (stabcc IDENTICAL, numstat 1/1) |
| SH3B-02 | fixed | P1 | PageReplay.cpp:106 LoadList clears m_entries before the rescan (a delete then played / deleted the replay one row above); the first open is unchanged (Refresh already cleared it) |
| SH3B-04 | fixed | R3 | SH3/Pages/PageReplay.cpp (Play arm of Message) the previous master mode (IMultiplayerSession::GetMode = Master::m_nMode, Multiplayer/Master.cpp:328; SetHost = Master::SetMode only stores the mode and picks the page objec |
| SH3B-05 | fixed | P1 | (memory part) PageLoadCareer.cpp:284,359 no write past m_saveLines[100][50] (patrol 99 with 51+ saves); NOT FIXED: the wrong labels of saves 51+ of patrol i < 99 (needs per-save storage: a new member or a resized array,  |
| SH3B-06 | fixed | P1 | CareerUtils.cpp:1064 GetFileWriteTime defines its outputs on failure (empty date text, 0); PageLoadCareer.cpp:489,499,680 delete / load arms: an unreadable selected date counts nothing as newer, an unreadable other date  |
| SH3B-08 | fixed | P1 | PageLoadCareer.cpp:647 load of a save: <name>.sav and crew_config_<name>.cfg must open before LoadCareer (which deletes the later patrol folders); otherwise the load error box |
| SH3B-09 | fixed | P1 | PageLoadCareer.cpp:553 deleting a completed patrol also empties the folders m_curPatrol - 1 and m_curPatrol |
| SH3B-11 | fixed | P1 | PagePatrolHist.cpp:167-168 the same fix in ShowPatrol |
| SH3B-12 | fixed | P1 | PagePatrolHist.cpp:261 patrol label formatted in a 0x400 local (NULL format -> "%d") and cut to buf[28] |
| SH3B-13 | fixed | P1 | (page part) PageUboatAces.cpp:114,137,153 the ace loop bounded by the 40-entry tables; with Nb = 40 the player's name is shown from g_PlayerName instead of written into m_name[40] (= m_count[0..]) -- not done: game/gameinfo.cpp CGameInfo::LoadAces (875): clamp Nb (m_nAces) to 39 and each NbVal to 10 |
| SH3B-14 | fixed | P1 | PageSetPlayerName.cpp:95 (96 after the include line) ListCareers stops at 100 names and skips folder names of 0x31+ characters (they cannot be career names; every game-made name is listed as before) |
| SH3B-15 | fixed | R3 | SH3/Pages/PageSetPlayerName.cpp ListCareers: cwd[0x104] (the size getcwd is told; a declaration change, not switch-gated: harmless in both states) and the cwd is restored on the h == -1 exit too (gated). |
| SH3B-16 | fixed | P1 | PageMuseum.cpp:429,530 ShowUnit / FillYears return when the selected list has no item at m_unit (no NULL m_items[0]); the m_category = GetCategory() resync is not applied (m_sel after the refill is not settled; with stoc |
| SH3B-17 | fixed | P1 | PageMuseum.cpp:446,462,464 ShowUnit returns on a NULL platform or a missing template unit |
| SH3B-18 | fixed | P1 | PageMuseum.cpp:173 LoadSides frees the previous side table |
| SH3B-19 | fixed | P1 | PageMuseum.cpp:153 GetCategory compares the list item in place (same strcmpi chain, no copy into name[20]; NULL item -> "") |
| SH3B-20 | fixed | P1 | PageTransfer.cpp:122,128 FillFlotillas fills at most 8 m_ids (9th+ active flotillas not listed; <= 8 unchanged) |
| SH3B-21 | fixed | P1 | (Transfer part) PageTransfer.cpp:133 no active flotilla: the current one is kept in m_ids[0] instead of exit(0) |
| SH3B-22 | fixed | P1 | PageTransfer.cpp:202 Transfer does nothing while no flotilla is checked (m_sel -1); the m_focusable change of the doc not applied (a visible UI state in a non-faulting path) |
| SH3B-23 | fixed | P1 | PageTransfer.cpp:219-220 the departure point's longitude and latitude stored in m_1d9e50 / m_departurePointLat (overwritten before use, as the doc says) |
| SH3B-25 | fixed | P1 | PageUboat.cpp:670,694 the partner station writes (0x2b / 3) skipped when FindCrewValue found none (no m_compCrew[-1][-1]) |
| SH3B-26 | fixed | P1 | PageUboat.cpp:542,612,638,2015 (FindRoomCfg -1: UpdateBoatType / ResetEquipDefaults / ResetCrewSlots / ResetGuns keep the current values), 574 (FillTypeList), 1530 (SetCampaign renown text), 2373, 2404 (SetupBoat), 2554  |
| SH3B-31 | fixed | P1 | PageUboat.cpp:1479 LoadTorpedo returns a slot to the stock only when its frame is a torpedo type 0..9 |
| SH3B-34 | fixed | P1 | PageUboat.cpp:1141,1150-1152 ScanEmblems: files with no or a 5+ character extension (or a name too long for CUboatEquip) skipped; the flotilla emblem name taken after the last '/' (or '\', or the whole value), extension  |
| SH3B-35 | fixed | R3 | SH3/Pages/PageUboat.h m_bac[8] (was 7; m_be4 and later members move by 8, size check 0xc50 + 8; CPageUboat is an exe class, no DLL exports it, every user includes PageUboat.h or uses only methods: PageTorpedo_ext.h's met |
| SH3B-38 | fixed | P2 | game/gameinfo.cpp:4426 MaxAmmoPerSlot 0 (missing key) loads as 1: g_maxAmmoPerSlot is read only by CPageShell, whose every-frame division by it faulted (exact 0 only; a negative value does not fault and is kept). A page- |
| SH3B-39 | fixed | P1 | PageShell.cpp:482 (types of mounts 4/5 reset with 0..3), 513..548 (a gun with id -1 adds nothing to m_300[-1]), 593 (the tail's i == 3 reads m_288[6] = m_300[0]._10[0], never written: read as none) (stabcc IDENTICAL exce |
| SH3B-41 | fixed | R3 | SH3/Pages/PageMessage.cpp Run (+ Layout split out, new member m_stabLabels in PageMessage.h): a Run while the box's loop is active (m_running) saves the outer box (texts, buttons/labels, result pointer, m_prevFocus, g_Me |
| SH3B-42 | fixed | R4 | SH3/Pages/PageGame.cpp ResetAlpha barrier loop (~566): the timeout is MP-106's (Wait turns false past the limit); the loop additionally calls PeekMessageA(PM_NOREMOVE) per pass (nothing is removed or dispatched; sent mes |
| SH3B-44 | fixed | P1 | PageNetSync.cpp:309 the joined text stops before the 64 KB buffer's end; 391 at most 64 lines (oldest dropped) and a received display time outside (0, 60] (0, NaN) becomes the stock 10 s |
| SH3B-45 | fixed | P1 | PageNetSync.cpp:384 (no player list: HandleMessage returns), 321/325 (no state / NULL player), 329 (peer unit index outside the 32 player slots skipped) |
| SH3B-46 | fixed | P1 | PageNetSession.cpp:562,701 HandleMessage case 2 returns on NULL src/dst; boat-class text copied bounded (StabCopy 16) |
| SH3B-47 | fixed | P1 | / SH3B-52 (PageLayout part) PageLayout.cpp:514 a NULL order string is "" (strlen(NULL)); the uncounted appends left as they are (the doc shows the 1 KB budget cannot be reached) |
| SH3B-48 | fixed | PX | sh3commands/SH3Commands.cpp:243 GetCommandName: NULL for CMD_ID(cmd) >= CMD_COUNT (callers: PageInterior SetupScreen tests NULL (SH3B-48 fix); Menu.cpp passes it to sprintf %s, which prints "(null)") |
| SH3B-49 | fixed | P1 | PageLoadInMission.cpp:123 ScanSaves lists only names ending in ".sav" (case as before) that fit name[0x100]; the delete arm's substring match was GW-DeleteFiles (gameinfo, already fixed: exact <name>.* match) (stabcc IDE |
| SH3B-50 | fixed | P1 | PageSingleMission.cpp:146,213 LoadMission / the unit-list change return when the list has no entry (stabcc IDENTICAL with the include as an #ifdef block + #line: a plain include reordered two COMDATs; numstat 12/3) |
| SH3B-52 | fixed | P1 | PageNavalAcademy.cpp:101 (course names), PageMain.cpp:258 (default player name), with PageTransfer.cpp and PageLayout.cpp above: NULL menu strings become "", copies bounded (stabcc IDENTICAL / IDENTICAL except local labe |
| SIM-01 | fixed | P3 | SH3Sim/Sim.cpp:476 extra lights past the 50 slots are dropped |
| SIM-02 | fixed | P3 | SH3Sim/Sim.cpp:378 WaveHeight grid indices clamped to 0..64 (finite inputs unchanged) |
| SIM-03 | fixed | P3 | SH3Sim/Airplane.cpp:329 autopilot roll NaN (0/0 at zero speed) becomes 0 after the clamp (finite values bit-identical) |
| SIM-04 | fixed | P3 | SH3Sim/AIShip.cpp:839 (vf32), :1119 (vf35), :1481 (vf37) null leader commander tested at the three call sites (Leader() untouched) |
| SIM-05 | fixed | P3 | SH3Sim/AIShip.cpp:1398,1400 SimAIShipAttack skips both group-link branches when me->m_p164 is 0 |
| SIM-09 | fixed | P3 | SH3Sim/Extensible.cpp:184,265 obj_Extensible / obj_Snorkel Init return 1 for a type outside 0..5 |
| SIM-10 | fixed | P3 | SH3Sim/Sensor.cpp:83 obj_Sensor Init returns 1 for a type outside 0..3 |
| SIM-11 | fixed | P3 | SH3Sim/Submarine.cpp:605,847-848,943,949 SetEngines writes rec[1] only with 2+ records; Vent sums only existing records; vf35 skips the engine switch with 0 records |
| SIM-12 | fixed | P3 | SH3Sim/Funnel.cpp:171 no smoke binding (Init returns 1) when the ship has no propeller records / no m_p8 |
| SIM-13 | fixed | P3 | SH3Sim/Ship.cpp:123, SH3Sim/Submarine.cpp:188 copy ctors zero the copied engine arrays (m_300 / m_370 m_p8, m_pC) |
| SIM-16 | fixed | P3 | SH3Sim/AIFight.cpp:620 (vf31), AIShip.cpp:839 (vf32), :1119 (vf35) leader must be IsKindOf(AIFIGHT_CLASSID) before the cmdr_AIFight cast |
| SIM-102 | fixed | P3 | SH3Sim/SubTorpedoSys.cpp:712 no external door controller: the door sound is skipped |
| SIM-104 | fixed | P3 | SH3Sim/SimNetEx.cpp:345 AI-fight point reader loop stops on a stream error |
| SIM-105 | fixed | P3 | SH3Sim/SimNet.cpp:488,493,500,514,522 block loop stops on error / size < 8 / size past len; slot >= 1024 rejected; null spawned controller skips the block |
| SIM-106 | fixed | P3 | SH3Sim/SubTorpedoSys.cpp:1075,1085,1087 (net 0x978/0x979: tube index bounded, no torpedo -> return), :1184-1185 / :1209-1210 (bank and reserve counts read into a local, entries past the allocated count consumed and dropp |
| SIM-107 | fixed | P3 | SH3Sim/Cannon.cpp:884 (Shoot ignores barrel >= m_nAmmo / type outside 0..3), :933 (sender skips muzzles >= 8), :1012 (state reader bounds m_n1A0 / m_n1A4); KGun.cpp:343 (net record index), :403 (state record index); DCRa |
| SIM-108 | fixed | P3 | SH3Sim/SimNetEx.cpp:108 bomb Release only when reading |
| SIM-109 | fixed | P3 | SH3Sim/Bomb.cpp:81,94, SimNetEx.cpp:66 null carrier link: no bay decrement, no reparent (Update falls through to the depth-charge update) |
| SIM-110 | fixed | R2 | Sim/Amun.h:110 ~CSimAmmo: no `s_ap44988[m_nSlot] = 0` when m_nSlot >= SIMAMMO_SLOTS (1024, the existing "no slot" value the ctor leaves when the table is full). No pointer arithmetic, no new member. SH3Sim/SimNet.cpp:442 |
| SIM-114 | fixed | P3 | SH3Sim/Cannon.cpp:385 the clamp now catches angles >= 90 deg (pi/2) and sets 85 deg; values below 90 deg unchanged (narrower than the entry's 85-deg clamp, so 85..90 deg mod data keeps its behaviour); :551-552 vf34 bisec |
| SIM-115 | fixed | P3 | SH3Sim/Cannon.cpp:895 (no shell controller: Shoot returns 0), KGun.cpp:179 (no geometry: skip the +0xA8 write), :266 (no charge controller: skip to the throw effect, the shot is consumed), :373 (net: return), DCRack.cpp: |
| SIM-116 | fixed | P3 | SH3Sim/AIShip.cpp:416, SH3Sim/AIHumanSub.cpp:74 the Init-failure returns after a successful cmdr_AIFight::Init give the weapons back &g_fSim108 (only those pointing at m_fSkill); not in Leave/dtor |
| SIM-117 | fixed | P3 | SH3Sim/Hedgehog.cpp:316 a missing charge of a pair is skipped inside the pair loop (the other one still fires) |
| SIM-201 | fixed | P2 | game/gameinfo.cpp:440,451 [INIT] Size missing/0 -> 75; :2605/2611/2617/2619 (ReInitCareerFile), :2660/2666/2672/2674 (ReInitPatrolsFile), :3614/3617/3623/3625 (Init) grow to at least m_curPatrol + 1 records and reset the |
| SIM-202 | fixed | P2 | game/Terrain.cpp:98 LoadSceneFile returns 0 when the file loaded nothing; :356 CForest keeps m_object = 0 (strrchr part not done: the only caller appends ".dat") |
| SIM-203 | fixed | P2 | game/TerUtils.cpp:739,759,771 GetHeight/GetCorners/GetSample return SEA_FLOOR for a tile that could not be loaded; game/TerrainMaps.cpp:155 ReadData writes 0 (deep water) for a missing tile (lon-180 wrap not done: GetMap |
| SIM-204 | fixed | P2 | game/TerUtils.cpp:20,43-44 RleDecode8/16 return -1 (LoadTile's error path) for a run past the source or the tile size (126*126 / 601*601) and for the -128 / -32768 count |
| SIM-205 | fixed | P2 | game/Env.cpp:171 Find falls back to the first type when neither the type nor the default type exists (remaining: a Terrain.cfg with no TerrainTypeDef at all still faults, since every sector needs a forest record) |
| SIM-206 | fixed | P2 | game/gameinfo.cpp:2695 getcwd bounded to cwd[256]; :2706/2708 LoadCareerList stores a name only for a counted folder (one per folder), at most 100 names of < 50 characters; g_nbCareer <= 100, so the >110 cleanup and its  |
| SIM-207 | fixed | B3 | (A part) game/gameinfo.cpp ~CMsgList frees the leftover message nodes; RemoveAll (on reload) left as is, freeing there would make swallowed messages reappear; the overflow is category B (FixMessageQueueOverflow) |
| SIM-210 | fixed | P2 | game/gameinfo.cpp:323 MsgOgg count <= 7; :880,884 aces <= 40 / values <= 100; :3934-3935 NbFlotilla clamped 0..8 (see SH3A-36); :3948,3952 NbDate/NbBases 0..10; :3981 a starting year outside 1939..1948 is skipped; :3986  |
| SIM-211 | fixed | P2 | game/gameinfo.cpp:5814 g_CampaignMode from the stream outside 0..3 -> 0; :5822 the -1 fill starts at max(m_count, 0); :5841-5853 extra tube values are consumed into the last slot; :5854 the seven counts are clamped to th |
| SIM-212 | fixed | P2 | game/gameinfo.cpp:2132,2134 ~CGameInfo frees the new[] tables with delete[] (the RemoveListener part not done: ~CGameSim has already DeleteMe'd the loader's objects when it deletes m_gameInfo, so finding the event source |
| SIM-213 | fixed | P2 | game/gameinfo.cpp:1596,1627 a side outside 0..2 contributes no renown; :1597 at most 100 sunk ships; :1598-1599 names/classes cut to 0x1d characters |
| SIM-214 | fixed | P2 | game/gameinfo.cpp:617,629,644 (save), :2969,2980,2994,3005 (ReadPatrolsFile), :3872,3882,3894,3904 (Init) the per-class list loops bounded to 20 and the sunk list to 100; the stored counts are kept (UpdateRenownInPatrol' |
| SIM-215 | fixed | P2 | game/scene.cpp:471 AddLoadError appends only while the name and the list fit their buffers; :484,:777 ReportLoadErrors / LoadScene write the '.' into an empty list without index -1 |
| SIM-216 | fixed | P2 | game/scene.cpp:1683 Answer case 4 success test needs a non-null object (a null one goes to the "already loaded" log); :1693, :1732 the log prints "?" when FindBypID finds nothing |
| SIM-217 | fixed | PX | SH3/Game.cpp:2078 AttachSlotModel: STAB_RET(!slots[index].object) before ->local.Init (slot left empty; DeleteAllSlotObjects tests object) |
| SIM-218 | fixed | P2 | game/gameinfo.cpp:1820-1839 FindHeadModels: cwd restored on the error path, too-long paths skipped, find handle closed; :1851 FindHeadFiles, :1871 CollectTgaFiles (<= 10 textures), :1889/1896 ScanHeadFolder (m_dat cleare |
| SIM-220 | fixed | P2 | game/ConfigureMan.cpp:50 DrawRank(-1) releases the render target before returning; :72 Rot normalised to 0..3; :111 InitRanks' WriteMessage test covers both sizes |
| SIM-222 | fixed | P2 | game/WaterObject.cpp:550 ComputeHorizon skips a triangle's three CLIP_EDGEs once m_horizonCount > 30 (m_horizon[32], pairs complete) |
| SIM-223 | fixed | P2 | game/scene.cpp:966-967, 999, 1069-1070 DrawMuseum tests m_lights and m_sunHalo (scene part) |
| SIM-224 | fixed | P2 | game/Env.cpp:122 GetType returns the default type's index for a cell outside the raster; Env.cpp:215 a TerrainTypes.raw smaller than dimX*dimY is dropped so the existing default fill is used (with the TerUtils fopen part |
| SIM-225 | fixed | P2 | game/Terrain.cpp:674,708 PlaceMines / PlaceNets return when "Dummy"/"NavalMine" or "AntiSubNetDummy"/"Col_AntiSubNet" are missing from the library |
| SIM-227 | fixed | P2 | game/Terrain.cpp:435 PurgeForests re-tests index i after an erase |
| SIM-228 | fixed | P2 | game/scene.cpp:1428 the object loop starts at 0 when m_814 is null (the m_814 part; the dangling-`next` part not done: no trigger shown and it needs deferred deletion, not an A fix) |
| UI-01 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| UI-02 | fixed | P6 | movietex/movietex.cpp:187 a .bik movie in a PRELOAD mode is switched to NO_PRELOAD_LOOP before the texture is sized (streamed; the dtor then also closes the Bink handle) |
| UI-03 | fixed | lead | earlier batch (see the Progress table of STABILITY_FIXES.md) |
| UI-04 | fixed | P6 | sh3commands/InOutCmd/KeyCmd.cpp:87 (orig 78) the bound is tested before every key write (message + return, as the per-command test); :44 negative MaxKeyCommandsNb -> 0 |
| UI-05 | fixed | P6 | menubase/menucontrols.cpp:2825,2829 InsertItem shift starts at m_numItems; pos < 0 rejected |
| UI-06 | fixed | P6 | menubase/menumanagers.cpp:293 DrawCursor returns for m_curCursor out of range / NULL material / NULL texture; :101,:104 the sprintf formats bounded with precisions (%.6s into msg[64], %.231s into file[256]; sh3.exe impor |
| UI-07 | fixed | P6 | menubase/menubase.cpp:33 Ease returns 0 (end of move) when r < 2^23 (garbage key index); valid t unchanged |
| UI-08 | fixed | P6 | menubase/menucontrols.cpp:2354,2362,2366,2375 MenuEditBox setters terminate m_text (owned buffer: at m_maxLen, it has maxLen+1 bytes; SetBuffer buffer: at m_maxLen-1) |
| UI-09 | fixed | P1 | PageCaptainLog.cpp:83 m_edit->SetMaxLength(0x3f6) instead of the raw m_maxLen store (no-op with the stock ini) |
| UI-10 | fixed | P6 | menubase/menucontrols.cpp:532,2777,2803,2834,2839,2869 (a) DrawScrambledText copy cut to 51 chars; (b) every type-1 strncpy (SetItem/AddItem/InsertItem shift+insert/RemoveItem shift) terminated at m_itemLen-1 |
| UI-11 | fixed | P6 | menubase/menucontrols.cpp:2770,2795,2825 (NULL text -> "" for types 1/2), :2864 (RemoveItem EngFrees the removed type-2 copy), :2900 (Grow returns before EngAlloc when n <= 0) |
| UI-12 | fixed | R3 | (remainder, the audit's listed sites) Menu/RadioReports.cpp OnMissionStart (0x1036, 0x103b + bounded strcat, 0x1037), OnPatrolEnd 0x1040, SendPatrolReport 0x104b..0x1050 (lines cut to 0x200 so text[0x1000] holds all seven lines), and the other listed sites. Round 3 (2026-11-27): the remaining 66 sites that pass a localised menu string as a format are checked too (SH3/Pages PageBarracks 27, PageUboat 10, CareerUtils 5, PageFinal 4, NetSettings 3, PageNetGameSettings 3, PageMissionOrder 2, PageShell 2, PageTorpedo 2, PageAcademy, PageCampaign, PageLayout, PageMain, PageNetMissionSettings, PageNetSync, PagePatrolHist, PageSingleMission 1 each), with the new `StabFmtCut` (sh3commands/StabFmt.h): a NULL format or a mismatched specifier gives the plain text, an output longer than the buffer is cut (through a heap buffer of the worst-case length), so every stock en/de text prints as before (checked against the stock strings). NetSettings formats into its own 0x400 buffer (the stock German 0xcba is 151 characters, s_text has 128). RadioReports 0x103b corrected: m_64 is the patrol grid's name (%s), the round-1 conversion passed it as an int and so printed the plain text. No site left out. |
| UI-13 | fixed | P6 | menubase/menubase.cpp:803 ~MenuItem also clears g_MenuHover_m5, g_MenuTipControl_z5 (== this), modal (RestoreModal) / prevModal |
| UI-14 | fixed | P6 | menubase/menucontrols.cpp:3386 UpdateMenuTooltip tests label.text for NULL |
| UI-15 | fixed | P6 | Menu/Gui/Dials.cpp:56,71 dialMin/realMin = 0, dialMax/realMax = 1, dial/crt/nw = 0 before the sscanf; :100 the SndList name copy stops at 127 characters (the rest of the name is skipped) |
| UI-16 | fixed | P6 | menubase/menucontrols.cpp:2238 vertical slider Down clears VK_DOWN |
| UI-19 | fixed | P5 | camera/CameraManager.cpp:179,311,331 camera index < m_nCameras at load, E008 `>=`, E004 search starts at m_nCameras-1 |
| UI-20 | fixed | P6 | Menu/NavMap.cpp:2280 m_zooms[0] = 1 in the ctor; :2507 negative MapsNb -> 0; :2510 g_mapViews zeroed after the new (GetMapView / broadcasts / DestroyMapViews already test NULL) |
| UI-21 | fixed | P6 | Menu/MapTools.cpp:351 CMapTool::Load rounds PointsNb down to even for the "Ruler"/"Range" sections (_strcmpi, already imported); :1156,:1222 both Draw loops also stop before an unpaired point |
| UI-22 | fixed | P6 | Menu/MapTools.cpp:697 CMapWaypoint::Load first empties the list (while (m_points) delete m_points; shared points do not free their objects): unsettled entry, applied because in the benign order the list is already empty |
| UI-23 | fixed | P6 | Menu/MapTools.cpp:1427 the mark label is formatted into a 512-byte temp with a checked format (StabFmtOk) and cut to m_label[0x14] (the _snprintf the entry asks for; sh3.exe imports none) |
| UI-24 | fixed | P6 | Menu/MapGrid.cpp:1798 bands 72-74 return "NO GRID" before AppendSub_49ca80 (the original's result, without the stray read) |
| UI-25 | fixed | P6 | sh3commands/InOutCmd/SubCmd.cpp:295 ctor sets m_gunCamera = -1; :801 the loop also ends after one round of 9-10-11 when the start value is outside the cycle (no counter needed) |
| UI-26 | fixed | P6 | sh3commands/InOutCmd/SubCmd.cpp:334 (Reset: no master = mode 0), :1216-1225 (4 radar cases test m_stations as the cases above), CameraCmd.cpp:56 (Update returns without m_camera), SoundCmd.cpp:55 (IsStationActive: no g_p |
| UI-27 | fixed | P6 | Menu/SoundSM.cpp:154 SetSoundVariant returns for NULL / < 2 / >= MAX_PATH names; :200 PlayExtMsg stops the parameter loop without controller/prefix/suffix (the message is still removed); :205 skips a value outside 0..6 f |
| UI-29 | fixed | P6 | Menu/RadioReports.cpp:961 the contact-line loop stops when the next line would not fit text[0x2000] |
| UI-30 | fixed | P6 | Menu/SaveMsgs.cpp:453,479 when the read overran (stream error) Serialize refills the payload from the current settings (the message's own OnSend), so OnReceive leaves them unchanged (no new member needed) |
| UI-32 | fixed | P6 | menubase/menubase.cpp:471 HitTest uses this->GetAbsPos (callers always pass the focus: identical) |
| UI-33 | fixed | P6 | Menu/PeriscopeView.cpp:1027 Draw returns without m_bar; :307-308 Refresh, :333 OnOpen stern group, :335 OnOpen m_recog, :343 OnClose, :548 m_compass, :554 m_recog, :1081 m_1f4/m_recog: each FindByID result tested where u |
| UI-35 | fixed | P6 | menubase/menucontrols.cpp:619 (Navigate: bounded 64-step copy of the walk, stops at a non-MenuControl target), :1060 (Open: FindByID result tested), :1078 (Back: return on NULL page) |
| UI-36 | fixed | P6 | (partial) Menu/TerrainPal.cpp:51 a palette shorter than 768 bytes is freed (GetFileSize, FileManager.dll, already imported; FileManager.h included in the STAB_ENABLED branch of the guard block); :75 Update does nothing w |
| UI-37 | fixed | P6 | movietex/movietex.cpp:168 share loop skips a controller without a file name; :182 bounded name copy (StabCopy, room for ".avi"); :213 AVIStreamRelease(pStream) after AVIStreamGetFrameOpen (NEW IMPORT avifil32!AVIStreamRe |
| UI-38 | fixed | R2 | EventCamera/EventCamera.cpp / .h, EvLaunch.cpp: |
| UI-40 | fixed | P6 | Intro/Windowless.cpp:443 EC_ERRORABORT / EC_USERABORT / EC_ERROR_STILLPLAYING also CloseClip (ends the loop); :622 CoUninitialize on the no-VMR9 return |
| UI-41 | fixed | P6 | Menu/GunSight.cpp:106 Select: no current ammo (< 0) returns false; :113 the selected-button store only for cur < m_count (the wild store). Deviation: an ammo index 4..6 with ammo = -1 is NOT refused (it is a valid CGun s |
| UI-42 | fixed | P6 | Menu/NavMap.cpp:1944,1962,2474 g_mapIcons[..][m_nSizeClass] index out of 0..3 -> 0 |
| UI-43 | fixed | P6 | Menu/NavMap.cpp:2353,2365 %259s in both sscanf (the stale-value behaviour kept) |
| UI-44 | fixed | P6 | Menu/PageLoading.cpp:434,441,448 bounded copies of g_LastMission / g_customMission into path[0x200]; :455 media.cfg appended only when it fits |
| UI-45 | fixed | P6 | sh3commands/InOutCmd/AI_SM_Actions.cpp:192 the re-post keeps p2/p3 |
| UI-46 | fixed | P6 | sh3commands/SH3Commands.cpp:38 GetCrewGroup bounded copy (StabCopy); :213 GetCommandID stops at 127 chars; :217 isalnum/isspace get unsigned char |
| UI-48 | fixed | P6 | menubase/menumanagers.cpp:630 on a reload the old section list is detached before Destroy (kept alive, a bounded leak of one text file per language change) so RemapTexts and every unremapped holder keep valid strings. No |


## Second audit (2026-11-27)

The stage-2 diff was audited again (docs/stability/audit2/README.md); the confirmed findings are fixed in commit 40c2b6a and later, per finding in docs/stability/audit2/fixes_*.md. Open: A2-SIM-01 part 2 (zone type -1, see the audit README), A2-MP-05 (needs a multiplayer run), A2-B-04 (GA-04 off), A2-B-03 in part (a stale departure point of an earlier career, mods only: accepted).


## Third audit (2026-11-27)

Findings, fixes and reviews: docs/stability/audit3/ (README of the round: verification.md, fixes_*.md, review.md). Behaviour notes from the review: an in-mission save is refused when any of its 13 files is read-only (the crew file, .msf, .map and the message lists too; 1.4b saved and kept a read-only side file, A3-REV-07). With a foreign (non-native) Multiplayer.act the side files are put in place by sh3.exe after the save command, so a crash in between can leave a mixed set (A3-REV-01; unsupported configuration).
