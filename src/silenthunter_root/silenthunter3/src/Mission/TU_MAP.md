# Mission project: translation-unit map (vanilla sh3.exe 1.4b)

Code range owned by this project: `0x4b26b0 - 0x4c9f3f` (0x4c9f40-0x4ca48f turned out to be menumanagers.cpp's head) (the next TU, `.\menumanagers.cpp`,
starts at `0x4ca490` and belongs to the menu project).

Function starts: `python re/archive/tools/mission_funcs.py <lo> <hi>` (Ghidra entries + 16-aligned
starts after int3 padding / switch tables; Ghidra misses ~190 functions in this range, mostly
vtable-only methods, adjustor thunks and MessageNet object creators).

Evidence used for boundaries: `__FILE__` strings (EngAlloc), `.rdata` ordering (string
literals, float constants, vtables are laid out in object order), `.data`/`.bss` ordering,
the `.CRT$XCU` initializer table at `0x53b000` (one dynamic initializer per global object,
in object order: see `0x51b3b0-0x51b640`), and call-graph locality (file-static helpers).

| TU | code range | rdata | data/bss | evidence |
|----|-----------|-------|----------|----------|
| `.\MisContacts.cpp`      | 0x4b26b0-0x4b3f7f | **0x529c78**-0x529e3f (fableX1 2026-11-15: the plain -1000.0f 0x529c78 / 7.13f 0x529c7c are this object's `kContactUnknown` (MisContacts.h) and `kContactTimerStep`, now in the source; the rest of this cell is the earlier reading) (strings "D".."R" 0x529c80-0x529c93 = the initializer literals of g_ContactFlagNames, first in the object; the plain -1000.0f 0x529c78 and the 7.13f COMDAT 0x529c7c before them belong to the object linked before MisContacts.obj: cl puts a TU's initializer literals ahead of its plain .rdata, so a plain item followed by these strings ends another object, whose (discarded) code first defined `__real@40e428f6`; fableC2 2026-11-15, sh3exe-link.md) | .data 0x53d088-0x53d0c3 ({flag, name} table 0x53d088-0x53d0bf, sUnitContact creator 0x53d0c0), .bss 0x554694-0x5546c3 | EngAlloc 0x4b3490 line 415; vtables 0x529cb0-0x529e24; creator registered by 0x51b3c0 |
| `.\MisTargeting.cpp`     | 0x4b3f80-0x4b51ff | 0x529e40-0x529e47 | .bss 0x5546c4-0x5546cb (g_pSubWeapon, g_bRealismRecognition) | **split from MisContacts (pb26, name FITTED: no __FILE__)**: CSubTargeting, PointInBox/RayBoxDistance, CContactsManager::GetContact/CycleTarget; its plain .rdata -1000.0f 0x529e40 (unreferenced) lies after MisContacts' last COMDATs (__FILE__ 0x529e24, 100000.0 0x529e38), then FLT_MAX 0x529e44 read only by RayBoxDistance 0x4b3fe0; start at PointInBox by grouping (only RayBoxDistance calls it) |
| `.\PlatformsInfo.cpp`    | 0x4b5200-0x4b54cf | 0x529e48-0x529e67 | | EngAlloc 0x4b5200 |
| `.\MisEvTrigObj.cpp`     | 0x4b54d0-0x4b604f | 0x529e68-0x529e87 | | EngAlloc 0x4b54d0 (lines 58, 124); plain -1000.0f 0x529e68 (unreferenced) ahead of its __FILE__ / 86400.0f / 91.0f COMDATs |
| `.\MisTDC.cpp`           | 0x4b6050-0x4b793f | 0x529e88-0x529ee7 | | **split from MisEvTrigObj (pb26, name FITTED: no __FILE__)**: CTDC, CTargetPtr, FindTubeSystem; its own plain-.rdata run 500, 3, 30, -1000, 10 (s_fWideGyroMargin, read 0x4b6e7c), 300, 1000, -15, 15, 45, 100 at 0x529e8c-0x529eb7 after MisEvTrigObj's COMDATs (one object has one plain .rdata section, first); "Sub torpedo controller not found" |
| `.\Logging.cpp`          | 0x4b7940-0x4b7eef | 0x529ee8-0x529faf | .bss 0x5546a8-0x5546cf | EngAlloc 0x4b7970; "Log Entry %d"; log-entry vtables 0x529ef8/0x529f1c |
| `.\UnitUtils.cpp`        | 0x4b7ef0-0x4b851f | 0x529fb0-0x529fbb | .data 0x53d0c4-0x53d0cb, .bss 0x5546d0-0x5547cf | **split from Logging (2026-11-11, name FITTED)**: SetTdcSpreadAngle..GetUnitPosition, g_fTdcSpreadAngle, g_szGridName |
| `.\MisSelection.cpp`     | 0x4b8520-0x4b8d5f | 0x529fbc-0x52a033 | .bss 0x5547d0-0x554803 | vtables 0x529fbc/0x529fd0/0x529ff4; EngAlloc 0x4b87d0 |
| `.\MisUnitsConfig.cpp`   | 0x4b8d60-0x4b9a4f | 0x52a034-0x52a0c7 | .bss 0x554808-0x554a87 (g_UnitSkin) | EngAlloc 0x4b8de0; PlayerSettings.cfg; plain -1000.0f 0x52a034 (unreferenced) heads its .rdata, then __FILE__ 0x52a038 and GetUnitTexture's strings (pb27) |
| `.\MisUnits.cpp`         | 0x4b9a50-0x4bc2df | 0x52a0c8-0x52a33f | .bss 0x554a88-0x554a9b (g_pSim, g_StartDate) | **split from MisUnitsConfig (pb27, name FITTED: no __FILE__)**: groups/spawning/kills, ctor 0x4ba830, dtor, Init, the server-side net events, CGunTargeting; its plain -1000.0f 0x52a0c8 (unreferenced) lies after MisUnitsConfig's COMDATs, then ".trace" (scene's pooled literal), the CUpdateLogicMsg vftables 0x52a0d8.. and 36000.0/34000.0 0x52a330; ReleaseDistantUnits/UpdateUnits know DistanceToPlayer 0x4b9c20 (knowscan); start at OnEngineUnitRemoved by caller grouping (ctor/dtor users) |
| `.\MissionGenerator.cpp` | 0x4bc2e0-0x4bed1f | 0x52a340-0x52a6ff | | EngAlloc 0x4bc5b0..0x4be820; Campaign_RND.mis |
| `.\MisFight.cpp`         | 0x4bed20-0x4c008f | 0x52a700-0x52a757 | (uses g_AirStrike 0x554c48-0x554c7f, MisUnitsDestroyed's) | EngAlloc 0x4bf05f, 0x4bfeef; the air strikes only since pb26 (no plain .rdata) |
| `.\ContactSettings.cpp`  | 0x4c0090-0x4c03ef | 0x52a758-0x52a947 | .bss 0x554aa0 g_ContactSettings (init 0x51b3e0) | **split from MisFight (pb26, name FITTED)**: CContactSettings; plain -1000.0f 0x52a758 (unreferenced) after MisFight's COMDATs, then the Contacts.cfg strings read only by Load 0x4c0090 |
| `.\CrewAI.cpp`           | 0x4c03f0-0x4c48cf | 0x52a948-0x52ab7b | .data 0x53d0cc-0x53d0f3 (CCrewAIConfig statics), .bss 0x554b18 g_CrewAI (init 0x51b3f0, atexit 0x51ca60) | **split from MisFight (pb26, name FITTED)**: CWeaponStations, angle helpers, crew AI tasks; plain -1000, 3, 30, -1000 at 0x52a948-0x52a957 (unreferenced) after ContactSettings' strings, then the crew-task vftables 0x52a958; the object start inside 0x4c0090-0x4c125f is FITTED (CWeaponStations has no own .rdata; caller grouping: the crew tasks call AngleDifference/MaxOf) |
| `.\MisNet.cpp`           | 0x4c48d0-0x4c81bf | 0x52aca8-0x52c33f | .data 0x53d0f4-0x53d12f (15 message creators, registered by 0x51b410-0x51b5d0) | EngAlloc 0x4c78e0 |
| `.\MisUnitsDestroyed.cpp`| 0x4c81c0-0x4c85ef | 0x52c340-0x52c553 | .bss 0x554c48 g_AirStrike (init 0x51b5f0 -> Load 0x4c8450) | EngAlloc 0x4c8250 lines 22/29/59; AirStrike.cfg strings precede CampaignRadioMessages' first vtable; .bss order (0x554c48 before the 0x554c80 line buffer) cannot come from one object |
| `.\CampaignRadioMessages.cpp` | 0x4c85f0-0x4c993f | 0x52c554-0x52c5a7 | .bss 0x554c80-0x564c7e (line buffer) | EngAlloc lines 40/47/57/327; 0x4c8e10-0x4c993f: only constant 0x52c598 lies before MisConsole's vtables, no own .bss |
| `.\MisConsole.cpp`       | 0x4c9940-0x4c9c5f | 0x52c5a8-0x52c6c3 | .data 0x53d138-0x53d143 g_MisConsole (init 0x51b600, atexit 0x51cc50) | EngAlloc 0x4c9b20 lines 81/83 |
| `.\SM_Mission.cpp`       | 0x4c9c60-0x4c9f3f | 0x52c6c4-0x52c70f | .bss 0x564c90 SME::CArgsParser (init 0x51b630), 0x564d34 action registrar (init 0x51b640 EngAlloc line 25, atexit 0x51cc90) | "ContactBearing", "IsContactTarget" |
| (not ours)               | 0x4c9f40-0x4ca48f | - | .bss from 0x564d38 | head of .\menumanagers.cpp: its ctor 0x4ca980 calls 0x4c9f40/0x4ca020 and writes 0x564d38, right after SM_Mission's registrar; no own rdata. Mission range therefore ends at 0x4c9f3f |

Refinements found while reconstructing
* MisEvTrigObj: EngAlloc lines 58 (0x4b5970), 124 (0x4b54d0).  0x4b6050-0x4b77d0 is a torpedo data
  computer (CTDC) without a __FILE__ string; its rdata 0x529e88-0x529ee7 lies between the two named
  TUs, so it may be its own TU.  Split off as MisTDC.cpp in pb26 (two plain-.rdata runs: see the pb26 pass).
* Logging starts at 0x4b7940 (log entry GetClassID returning -1, 0x4b7950 GetListTail); EngAlloc
  line 18 (0x4b7970), 84/85 (0x4b7a80 CLogbook::Load).
* MisSelection ends at 0x4b8d5f: 0x4b8d60/0x4b8d90/0x4b8da0 are CMisUnitsConfig methods (player unit
  at +0x88, PlayerSettings CIniFile array).  .data 0x53d0c8 (selected part, -1) is MisSelection's.
* 0x554a88 is `CSimulation* g_pSim`, defined in MisUnitsConfig.cpp (ctor 0x4ba830 sets it, dtor
  0x4baa50 clears it); 0x554a8c is the mission start time.
* MisFight 0x4c2310 CheckGunTarget (2026-11-03, worker TQ): written after the gun-crew views
  (SGunCtl/SGunNode/SCrewUnitView), STUB at 11 bytes: the original loads the gun list before the
  fmul by DEG2RAD and keeps `gun` in ebx / the bearing in ebp; not an ordinal tie (0..63 sweep).
  MisContacts.cpp declares it `void (SContactView*, sUnitContact*, int, int*)`; the body returns
  bool (al) - request for the MisContacts owner.
* MisFight ends at 0x4c48cf (rdata to 0x52ab7f); .bss 0x554aa0 = contact settings (init 0x51b3e0 ->
  0x4c0090 Load), 0x554b18 = CrewAI config (init 0x51b3f0, atexit 0x51ca60).
* MisNet starts at 0x4c48d0: the creators' GetCreator/GetName (0x4c48d0-0x4c4aa0) return MisNet's
  .data creators 0x53d0f4+ and name strings 0x52ab80+.  It also owns the CUpdateLogicMsg template
  copies placed in MisUnitsConfig's range (0x4b9e40, 0x4b9f50, 0x4ba720-0x4ba800).
* MisUnitsDestroyed starts at 0x4c81c0 (list clear / link helpers used with 0x4c8250).
* MissionGenerator: EngAlloc lines 22, 429, 450, 550, 692, 744; 0x4bc3c0 (TVector(int)) and
  0x4bc8c0 (CEarthCoords copy ctor) are shared COMDATs first emitted here; both are annotated
  (MATCH) at the end of MissionGenerator.cpp (2026-11-03, uncovered-functions pass).
* MisContacts: .bss also holds 0x5546a4 (static name buffer, 0x4b2700), 0x5546c4
  (g_pSubTargeting) and 0x5546c8 (realistic-targeting flag).  EngAlloc lines: 0x4b3710 -> 312,
  0x4b3490 -> 415 (so address order != source order here, as in MisFight).

Notes
* Boundaries marked tbd are refined by the per-TU work; see each TU's header comment.
* Identical COMDAT folding (/OPT:ICF) is active: tiny bodies such as `ret` (0x4c4d80),
  `mov eax,2; ret` (0x412db0) and `ret 4` (0x516bd0) are shared by unrelated vtables.

Tools (E:\SH3\re\tools, one owner each: the Mission project)
* mission_funcs.py (function starts incl. Ghidra misses), mission_raw.py / mission_dump.py
  (annotated original disassembly), mission_tu.py (data refs per function), mission_vtbl.py
  (vtables with import thunks resolved), mission_tailasm.py (compact original disassembly).
* mission_match.py: sh3match.py with global (non-greedy) annotation binding.
* mission_cmp.py <obj> <sym> <addr> [-d]: compiled vs original side by side (merged
  mission_cmp/mfcmp/mgcmp/diff); mission_objdis.py <obj> [sym]: compiled .obj disassembly
  (merged objdis/mfdis/tailobj); mission_asm.py: /FA listing of a scratch .cpp.
* mission_bss.py / mission_bssorder.py: .bss layout of a TU's globals (hash order of decorated
  names) and name selection; mission_reorder.py / mission_tailbind.py: annotation block
  ordering / __LINE__ padding.
* .data 0x53d130/0x53d134 (pointers to .bss 0x564c88/0x564c80, unreferenced) lie before MisConsole's
  0x53d138: probably CampaignRadioMessages'.

## Behaviour fixes (wrong constants corrected, 2026-11-04)

Found by re/archive/tools/literal_scan.py (constants of STUB bodies, which sh3match does not compare) and
checked against the constants each original function loads:
* MisEvTrigObj CTDC::Solve 0x4b63d0: knots factor 0.51499999f -> 0.51499933f (original 0x529184 =
  3f03d6ff), 2*pi 6.2831855f -> 6.283185f (0x520a6c = 40c90fda), rad->deg 57.29578f -> 57.295784f
  (0x528f34 = 42652ee2).  The old values occur nowhere in sh3.exe.
* MisFight CWeaponStations::EvaluateTarget 0x4c07a0: rad->deg 57.29578f -> 57.295784f (0x528f34), twice.
* MisFight CGunCrewTask::AAGunFire 0x4c3880: shell flight time factor 0.0025f -> 0.0018181818f (1/550;
  0x4c3a7a `fmul dword [0x52ab48]`, 0f50ee3a).
* SM_Mission FindContactInSector 0x4c9c60: rad->deg 57.29578f -> 57.295784f (0x528f34), twice.
Left as code shape (the source constant is right): MissionGenerator AddEscorts/AddPlayerSubs, MisFight
UpdateAirStrikes/CreateAirStrike, CampaignRadioMessages CRadioMessageList::Update fold the 2^-32 of the
random helper into the constant (ours = original x 2^-32); UpdateAirStrikes line 234 promotes 3.0f to a
double 3.0 (the original loads 3.0f) -- fixed in the logic audit below.

## Logic audit (2026-11-04, worker MW)

Method: `re/archive/tools/sh3_audit.py <TU.cpp>` (new; kernel_audit's fingerprints for sh3.exe TUs) compiles
the TU and compares every non-MATCH annotation with the original: call targets (also cross-checked
by aligning the call/data operands of the two listings, so a wrong callee shows up even under another
name), jcc kinds, x87 compare masks, immediates, field displacements, loaded float constants by value
and data globals. Every flagged spot was then read in the disassembly (`disasm.py`, `sh3_rawdis.py`).
`literal_scan.py sh3exe` over all 13 TUs: before 1 suspect (UpdateAirStrikes 3.0 double), after 0
suspects; the 16 informational "x 2^k" hits are all the folded `Random32() * 2^-32` scale (shape).

### Behaviour fixes (genuine logic differences, with evidence)
* MisFight EvaluateTarget 0x4c07a0 (re-derived from the disassembly):
  * the shell arc is centred on the true bearing `((CEarthCoords*)m_n10)->AngleTo(*unit)` (0x4c0b6e
    `call 0x4909c0`, ecx = [this+0x10]), not on BearingTo (relative to the mount); same for the
    obstacle bearing in the ship loop (0x4c0d53);
  * slope = atan(cover / range * 0.5) (0x4c0b8a fmul frame 0x14 = cover), not `top`;
  * superstructure height: `v = bottom (+ deck*0.2 when bottom > minElev, else + deck with spread 0.1)`,
    span = clamp(v) - clamp(top) (0x4c0a72-0x4c0b1d; constant 0x51ff58 = 0.2, the draft had 0.7 and
    used `elev`/`elevation`);
  * traverse clamp: `if (!inL) left = from; if (!inR) right = to;` (0x4c0be9/0x4c0bf3; the draft
    swapped from/to); the arc test is `fabs(AngleDifference(right, left) * halfWidth / (2*slope)) < drop`
    (0x4c0bfb `fadd st0,st0` of the slope, divisor frame 0x2c), not `* 2 * halfWidth / range`;
  * ship loop: `along <= 1 -> skip`, oslope = atan(ocover/along*range/range*0.5), the height test is
    `tB*10 - elev < (oB*10 - elev) / along * range -> return false` (0x4c0dcc-0x4c0e0c; the draft had
    `!(x) * k * slope` and `slope`), right is tested first (`inR`), then `left = oright` / `right = oleft`;
  * terrain ray: from = {own x, elev*0.1, own z}, dir = normalized target - from with the target's
    height `(bottom - top) * 0.3` (0x5204b8 = 0.3, draft 0.5), length `(range + 5) * 0.1` (0x51fcec = 5.0,
    draft `aim + 100`), passed as `Intersect(from, len, &ray)` with a Kernel sRayTracingParams view
    (STerrainRay: org +4, dir +0x10, tmin 0 +0x1c, tmax +0x20; 0x4c0f00-0x4c0f8d);
  * outputs: `*out1 = range` (0x4c0f98 fld frame 0x24), `*out2 = aim`; the draft stored the slope;
  * compares: `range > maxRange` (0x4c0974 test ah,41h/je), `elev < min || elev > max`,
    `muzzleSpeed <= 0` (NaN cases).
* MisFight CSpeedTask::Execute 0x4c3c40: gun readiness `if (m_fAngle[i] >= 0.6f) continue;`
  (0x4c3d8d `test ah,1 / je`); the draft's `!(x < 0.6f)` also skipped NaN.
* MisContacts FindNearest 0x4b3190 / FindNearestEx 0x4b3270: the nearest contact is taken with
  `d < maxDist` (0x4b3321 `test ah,5 / jp`), not `<=` (ties went to the later contact).
* MisContacts RayBoxDistance 0x4b3fe0: `t < best` (was `t <= best`) and `!(best < 0)` (NaN), now MATCH.
* MisContacts UpdateClosest 0x4b2f80: called an undefined `ContactDistance`; the original calls
  `CEarthCoords::FastDistanceTo` (0x4b307a/0x4b3087 `call 0x4ab260`), now used.
* MisUnitsConfig SetupPlayerUnit 0x4b8de0: the CUnit EngAlloc pushed line 53 (`push 0x35`), the
  original 52 (0x4b8f.. `push 0x34`); the two ini reads now share a line (line count kept with a blank).
* MisFight UpdateAirStrikes 0x4bf4d0 (the known 3.0f): the ratio `(r - dist) / r` is float-typed in the
  original (`fmul dword [0x520640]` = 3.0f and `fadd dword [0x51dab0]` = 1.0f at 0x4bfe6d/0x4bfe73 and
  0x4bfc3f), written `(float)((r - dist) / r) * 3.0f + 1.0f` / `(float)((r - dist) / r) + 1.0f`. No
  rounding store in either; the value is the same, so this is a type error in the source, not a value
  change. literal_scan now 0 suspects.
* MisContacts FindNearestEx 0x4b3270 (header fix, 2026-11-04 worker MW2): MisContacts.h declared
  (pos, flags, side, filter, accept, ctx, maxDist); the original reads its argument slots as (pos, unused
  int, flags, float maxDist, void* ctx, filter, accept): 0x4b3271 `[esp+0x14]` = maxDist (arg 4), 0x4b328f
  ebx = `[esp+0x28]` = accept (arg 7), 0x4b3294 ebp = `[esp+0x24]` = ctx (arg 5), 0x4b32be `[esp+0x20]` =
  flag mask (arg 3), 0x4b32db `call [esp+0x30]` = filter (arg 6), arg 2 never read. Every caller (MisFight.h
  view, 0x4c3c9b pushes) already used that order, so the body tested the caller's `side` (m_n124) as the
  flag mask and called the wrong pointers. MisContacts.h and the body now use the real order (no caller
  change needed); header_guard clean, sh3recheck no losses from it.

### Behaviour fixes (second pass, 2026-11-04, worker MW2)
* MisFight UpdateAirStrikes 0x4bf4d0: three compares inverted at the boundary/NaN:
  * 0x4bfb10 `fcomp dist / test ah,5 / jnp skip`: a target is skipped only when `range*1000 < dist`; the
    draft required `range*1000 > dist` (the equal case was skipped);
  * 0x4bfbcb and 0x4bfdc1 `fcomp 50000.0 (0x52a750) / test ah,5 / jp`: the "near a submarine" branches
    test `nearestSub[ts] < 50000.0`; the draft had `!(nearestSub > 50000.0)` (differs at 50000 and on NaN).
* MisFight CGunCrewTask::AAGunFire 0x4c3880: the fuze distance is a local initialised to 0 before the gun
  loop (0x4c3900 `mov [esp+8],0`, later `[esp+0x10]`). The lead/fuze computation runs only `if (fuze ==
  0.0f)` (0x4c3a3e-0x4c3a4d `fld 0 / fld [esp+0x10] / fucompp / test ah,44h / jp`), stores the
  result in that local (0x4c3ae4 `fstp [esp+0x34]` at push depth 0x24), and both SetFuze calls multiply by it
  (0x4c3aed and 0x4c3b17 `fmul [esp+0x10]` slots). So the first AA gun's fuze distance is reused for the
  others. The draft tested `dist != 0` and passed `dist` to the second SetFuze.
* MisFight CGunCrewTask::SelectTargetInSights 0x4c2ab0 and CTargetTask::SelectAttackTarget 0x4c4490: the
  best target is taken with a strict `<` (0x4c2c61 / 0x4c468b `fcom best / test ah,5 / jp`); the drafts
  used `<=`, so ties went to the later contact.
* MisFight ComputeDeckGunAim 0x4c1990: the final clamp is `if (v < 1.0f) m_f3c = 1.0f` (0x4c1cfd `fcomp
  1.0 / test ah,5 / jp`); the draft's `!(v > 1.0f)` also clamped NaN.
* MisEvTrigObj CTDC::Solve 0x4b63d0: the tube-angle test is `!(angle >= 0.0f)` (0x4b64d0 `fcomp 0 / test
  ah,1 / je`, true on NaN); the draft's `angle < 0.0f` was false on NaN.
* MissionGenerator AddPlayerSubs 0x4bd4c0: the three sector picks are `lo >= hi ? hi : random` (test ah,1
  / jne, `hi` block first); the draft's `lo < hi ? random : hi` returned `hi` on NaN.
* MisUnitsConfig GetUnitTexture 0x4b9260: the original imports `_strnicmp` (IAT 0x51d6a4, the only
  *nicmp import of sh3.exe); the draft called `strnicmp`, which would add a second MSVCR71 import.

### Shape-only changes (same logic, second pass)
* Random scale `Random32() * 2^-32 * k`: cl folds `x * c1 * c2` into one constant unless the product is
  parenthesised. `(Random32() * 2^-32)` in MissionGenerator's Rand01, MisFight.h's RandomUnit/RandomDouble
  and `100.0 * (Random32() * (1.0 / 4294967296.0))` in CRadioMessageList::Update load the original's two
  constants (2^-32 at 0x51ff00, then k). Every "folded 2^-32 scale" difference is gone (literal_scan
  informational hits too): CreateAirStrike 530 -> 123 bytes, AddPlayerSubs 471 -> 260.
* MissionGenerator: `RandomIndex(int n)` inline (one line, on the former blank line 93, so __LINE__s are
  unchanged) for the AddPlayerSubs shuffle: the original keeps n in a stack temp for `fimul` (84 bytes left).
  AddEscorts' index draws are unaffected by it, so they keep the plain form.
* MisContacts UpdateContact 0x4b3710: `(IsSurfaceType(type) || IsAirType(type)) ? 0 : 100`
  (SimExternalData.h inlines) instead of the open-coded ranges: 21 -> 8 bytes.
* MisNet: NetSwap64 takes the value as one `unsigned __int64` (MisNet.h declaration, the WriteDouble /
  ReadDouble inlines and the definition). This reproduces the 8-byte argument push after the destination
  in ReadDouble 0x4c6291-0x4c62a2. The definition reads the halves through a FITTED `volatile unsigned int*`
  view, which gives the per-byte reloads (same role as the old volatile parameters). ReadDouble 0x4c6270 is
  now MATCH; WriteDouble and NetSwap64 still match; MisNet 260/260.

Shape-only changes (same logic): FindSpeedIndex goto-top loop (MATCH), PointInBox external linkage
(was static: cl gave it a register convention; MATCH), ManGuns/UnmanGuns read `m_slots[i]` directly
(MATCH), Turn single SetRudder call (51 -> 38 bytes), OnUnitDestroyed 0x4bb740 re-marked STUB (it was
annotated FUNCTION but differs by an ebx/ebp swap; a 1..63 ordinal-pin sweep does not change it).

### Audit table (V = logic verified by hand, U = unverified; class = what still differs)
| TU | STUB | V/U | remaining difference |
|---|---|---|---|
| CampaignRadioMessages | 0x4c87d0 Seek | V | minute test via setge, field preloads (block order) |
| | 0x4c8940 Load | V | parser checked block by block (sscanf slots, '@'/'^' loops, line 327); registers/slots |
| | 0x4c8e10 Update | V | scale unfolded (shape); `<=` range roll as fcompp/test 41h; stack slots |
| | 0x4c9330 ReportContacts | V | registers (group in esi/ebx); names only |
| | 0x4c9550 UpdateRadioReports | V (calls) | callee names only (cross-check), registers |
| Logging | 0x4b7a80 CLogbook::Load | V | registers (this spilled), inline GetListTail shape |
| MisContacts | 0x4b2f80 UpdateClosest | V | fixed callee; array/stack layout |
| | 0x4b3190 FindNearest | V | fixed compare; arg-slot copy of maxDist |
| | 0x4b3270 FindNearestEx | V | fixed compare and parameter order (header fix); arg-slot copy of maxDist |
| | 0x4b3490 UpdatePlayerContact | V | dead `add eax,0x58` (vector copy shape) |
| | 0x4b3710 UpdateContact | V | 8 bytes: temp registers of the type/side copy (helpers form, shape) |
| | 0x4b4120 GetContact | V | hoisted global loads / tail call turned into a loop |
| | 0x4b4200 CSubTargeting::Init | V | sizes/ids/offsets checked; FindByID import cached in ebp |
| | 0x4b4430 CycleTarget, 0x4b4bd0 ctor | V | registers (ctor: argument preload order, 12 bytes) |
| | 0x4b4750 LockTDC | V | `false` kept in bl across SelectPart (3 forms tried) |
| | 0x4b47b0 / 0x4b48c0 TargetWith*Gun | V (calls) | callee names only |
| MisEvTrigObj | 0x4b5820 / 0x4b5af0 Tonnage | V | IsSubmarine/Surface/AirType inlined from SimExternalData.h (original calls them) |
| | 0x4b63d0 Solve | V | fixed NaN compare (second pass); gyro spill slot |
| | 0x4b6510 SetBearing | V | one fxch (operand order of aob+adj; 2 forms tried) |
| | 0x4b6ff0 SelectTube, 0x4b71e0 SetTubeMask | V (calls) | PlayGameSound = SendCommand 0x50fa20 (name only) |
| | 0x4b7510 SetManualMode | V | GetNextTube called (original inlines it) |
| | 0x4b7600 Observe | V | CEarthCoords init order, registers |
| MisFight | 0x4bee70 CreateAirStrike | V | scale unfolded; dy kept on the x87 stack in the original (123 bytes) |
| | 0x4bf4d0 UpdateAirStrikes | V | fixed 3 compares (second pass); odds roll fcompp form, frame 0x10 larger |
| | 0x4c07a0 EvaluateTarget | V | fixed (above); elev-arc loop unrolled by cl, frame |
| | 0x4c1100 Aim | V | block layout ("turn off" path placement) |
| | 0x4c1480 CanAttack | V | registers |
| | 0x4c1700 Start, 0x4c2200 ctor | V | MATCH (hA2 second sweep: SGunSettings groups) |
| | 0x4c1990 ComputeDeckGunAim | V | fixed NaN clamp (second pass); case 1/3 sweep blocks tail-merged by cl |
| | 0x4c1d60 RandomizeAimError | V | first RandomBetween compares max vs min (same NaN result); slots |
| | 0x4c2310 CheckGunTarget | V | MATCH (hA2 second sweep) |
| | 0x4c2440 Attack | V | duplicated success tail merged by cl; registers |
| | 0x4c2740 Turn | V | push-0 hoist / call duplication |
| | 0x4c2ab0 SelectTargetInSights | V | fixed `<` (second pass); CEarthCoords copy vptr stores, registers |
| | 0x4c3880 AAGunFire | V | fixed fuze cache (second pass); ComputeLead = LerpVector 0x4a5010 (name) |
| | 0x4c4490 SelectAttackTarget | V | fixed `<` (second pass); CEarthCoords copy, registers |
| | 0x4c3c40 CSpeedTask::Execute | V | fixed compare; block order |
| MisNet | 0x4c6270 ReadDouble | MATCH | NetSwap64(unsigned __int64) (second pass) |
| MisSelection | 0x4b8920 Update | V | MATCH (hA2 second sweep: double local) |
| | 0x4b8b10 Selection_GetWorldPos | V (calls) | MATCH (hA2 second sweep: double local) |
| MisUnitsConfig | 0x4b8de0 SetupPlayerUnit | V | fixed line; `lea ecx,&ini` hoisted into the second test |
| | 0x4b9260 GetUnitTexture | V | fixed import `_strnicmp`; Is*Type inlined (original calls them); tail merge |
| | 0x4b9c20 DistanceToPlayer | V | `!(d < dist)` confirmed; inline distance evaluated twice (recipes item 4) |
| | 0x4ba830 ctor | MATCH | +2c18..+2c24 are one subobject (SNetSlots m_net) |
| | 0x4bb740 OnUnitDestroyed | V | ebx/ebp swap |
| | 0x4bc120 UpdateTarget | V | MATCH (hA2 second sweep) |
| MissionGenerator | 0x4bc6b0 IsGroupAcceptable | V | MATCH (hA2 second sweep: CUnit* helper) |
| | 0x4bc9f0 PlaceNear | V | unit load scheduled before fld (6 bytes; local copies tried) |
| | 0x4bcbb0 IsNearShallows | V | z kept on the x87 stack (fcom) vs reloaded; frame 8 bytes larger |
| | 0x4bcd60 AddEscorts | V | all constants/lines/branches checked; Random32 import cached in ebp, registers |
| | 0x4bd4c0 AddPlayerSubs | V | fixed NaN picks (second pass); 84 bytes: shuffle/temp slots |
| | 0x4bdc30 PickTargetGroup | V | all filters, 100 km test, pick/pairing checked; registers/slots |
| | 0x4be820 Generate | V (calls) | Reseed = CTerrainTiles::Flush 0x507480 (name only) |
| PlatformsInfo | 0x4b5200 SPlatformInfo, 0x4b5320 | V | memset/store scheduling (7 bytes); sum order + this in ebx (3 forms tried) |
| SM_Mission | 0x4c9c60 FindContactInSector | V | early `return false` duplicated in sh3.exe; slots; IsSurfaceShipType = IsSeaUnitClass 0x490920 |
| | 0x4c9e90 CIsContactTarget::Execute | V | MATCH (hA2 second sweep: lo/hi at function scope) |
Totals: 62 non-matching annotations before the second pass; first pass verified 25, second pass (worker MW2)
verified the other 37 (36 V + ReadDouble MATCH). 61 non-matching, all V.
Counts (sh3match): MisContacts 57 -> 59/71 (0x4b3f80 PointInBox, 0x4b3fe0 RayBoxDistance), MisEvTrigObj
63 -> 64/72 (0x4b68b0), MisFight 92 -> 94/110 (0x4c1e80, 0x4c1f30); the others unchanged.
Second pass: MisNet 259 -> 260/260 (0x4c6270 ReadDouble); all other TUs unchanged (CRM 9/14, Logging 33/34,
MisContacts 59/71, MisEvTrigObj 64/72, MisFight 94/110, MisSelection 16/18, MisUnitsConfig 53/59,
MissionGenerator 14/21, PlatformsInfo 2/4, SM_Mission 3/5).

### Requests
* (done) MisContacts.h: FindNearestEx parameter order.
* (done) MisUnitsConfig.h ctor 0x4ba830: the four ints +2c18..+2c24 are one member subobject
  (`SNetSlots m_net`) whose inline ctor body assigns 1, 0, then +2c24 before +2c20. A probe shows only
  this form reproduces both sh3.exe's store order and the `push 1 / lea ecx` hoisted above all four
  stores (0x4ba943-0x4ba961); a two-int subobject fixes the 2c24/2c20 order but not the hoist. Uses in
  MisUnitsConfig.cpp/MisNet.cpp now read m_net.*; header line count kept. Now MATCH (MisUnitsConfig 54/59).
* (done) CNetArchive::ReadDouble 0x4c6270: solved in MisNet.h (NetSwap64 takes an unsigned __int64).
* (done) CheckGunTarget 0x4c2310: MisContacts.cpp's declaration already returned bool, but its parameter types (SContactView*, sUnitContact*) disagreed with MisFight.cpp's definition (sController*, SContactView*), so the two TUs mangled different symbols. Unified on `bool CheckGunTarget(sController*, sUnitContact*, int, int*)`: MisFight takes `sUnitContact* c` (used only as a byte pointer), MisContacts casts its view to sController*. Codegen unchanged (still 11 bytes); MisFight 94/110, MisContacts 59/71.

## 2026-11-10 sweep (helper hA)

Kept (all behaviour-neutral unless stated; sh3recheck 0 losses after each):
* PlatformsInfo SPlatformInfo ctor 0x4b5200 (7 -> MATCH): sprintf reads the member `m_pPlatform->m_szIcon` (just
  assigned) instead of the parameter; that moves the `file[0] = 0` byte store before `xor eax,eax`. PlatformsInfo 2 -> 3/4.
* MisContacts CycleTarget 0x4b4430 (12 -> MATCH): no `dir` local, `GetContact(backwards ? 2 : 3, c)` in the call.
* MisContacts LockTDC 0x4b4750 (41 -> MATCH): result local set in each branch (`locked = true;` / `else { locked =
  false; SelectPart(..); }`) and one `return locked;` (the false lives in bl across SelectPart).
* MisContacts FindNearest 0x4b3190 (183 -> MATCH), FindNearestEx 0x4b3270 (47 -> MATCH): the running best distance is a
  local copy `float bestDist = maxDist;`; cl homes that local in an argument slot (the "arg-slot copy" of the old notes).
  MisContacts 59 -> 63/71.
* MisUnitsConfig SetupPlayerUnit 0x4b8de0 (16 -> MATCH): `if (m_bMultiplayer == 1) return; if (!m_n08) return; {..}`
  (two early returns; the second exit enters the ~CIniFile tail after its `lea ecx,&ini`). 54 -> 55/59.
* MisEvTrigObj Observe 0x4b7600 (35 -> MATCH): `CEarthCoords pos;` only (the explicit zero stores were not in the original,
  the ctor zeroes it) and own's position read through `CEarthCoords* op = &own->m_pos` (FITTED, register ranks).
* MisEvTrigObj SelectTube 0x4b6ff0 (50 -> MATCH) and SetTubeMask 0x4b71e0 (119 -> MATCH): tube fields in index form at
  every use (`m_pTubes->m_pTubes[t].f`, final IsTubeReady written out; no STube* local). FITTED.
* MisEvTrigObj UpdateTonnageObjective 0x4b5820 (123 -> MATCH) and UpdateTonnageTrigger 0x4b5af0 (152 -> MATCH): the side
  filter reads `obj->m_nArg2` / `trig->m_nArg2` at each test (no `side` local, IsExcludedBySide written out in the
  trigger); the side==1 re-test after IsSubmarineType() then stays. MisEvTrigObj 64 -> 69/72.
* CampaignRadioMessages Seek 0x4c87d0 (78 -> MATCH): NotBefore(e, year, month, 0, 0, 0) written out with the (year,month)
  and (day,hour) pairs read into locals first, goto found (FITTED; same logic). 9 -> 10/14.
* MissionGenerator IsGroupAcceptable 0x4bc6b0 (83 -> 2 bytes, still STUB): the unit type is re-read at each use (no `long t`
  local); this keeps the original's `t >= 0` retest. Left: the leader load uses ecx (original eax); nested ifs, `(*&)`,
  comma local, if/else of the returns: no change.

Dead ends (do not repeat):
* MisSelection Update 0x4b8920: loop of 3, operand swap, pos/off fetch order, inline VecAdd, per-row reorder: all 4 bytes.
* MissionGenerator PlaceNear 0x4bc9f0: px local, unit local, `(&unit->m_dX)[0]`, inline jitter: 6 bytes.
* PlatformsInfo CPlatformsInfo ctor 0x4b5320: m_pLibrary-> reads (sum / loops / both), reversed sum, PI_Size helper,
  `+=` chain, `sizeof * m_nInfo`: no gain (267..300).
* MisUnitsConfig UpdateTarget 0x4bc120: c via if/`!obj ?`, split chain locals, src inlined: 5 bytes (or worse).
* MisContacts UpdateContact 0x4b3710: m_pUnit store per branch / after, side/type order, `flags & 0x41` inline,
  `c->m_pUnit->IsKindOf`, `n = count`, m_flags re-reads, chained prevFlags: 8 bytes at best.
* MisContacts CSubTargeting ctor 0x4b4bd0: mission/p stores first, swapped, in the zero run: 12+.
* MisFight CGunCrewTask ctor 0x4c2200 / Start 0x4c1700 / Attack 0x4c2440: 0..63 typedef pin sweep after the includes is
  flat (37 / 62 / 53 bytes at all 64): not ordinal ties. Ctor body stores (any form) come after the sAutoPointer ctors
  (worse). Start: the two int runs written as `for (k < 2) { int* a = &m_n10 + 5*k; a[0..4] = 1,2,0,2,1; }` gives the
  original's [0],[4],[1],[2],[3] store order for the ints (62 -> 49) but the pushes of the Assign calls still sink; not kept.
* MisFight Turn 0x4c2740: the original has two SetRudder calls (if speed > 0 { rate = -rate; call } else call) with the helm
  reloaded in each arm; written so, cl hoists the common helm loads above the branch (51 bytes); `(*&m_pOwner)`, `rate =
  -rate` in the argument, early return: same.
* MisEvTrigObj SetBearing 0x4b6510: `double adj` gives the original's fxch/kept-and-popped shape (item 32) but loads qword
  constants (3 bytes + 3 relocs): not a double. aob/adj order, chained store, double aob, (double) cast, ternary: 33.
* MisEvTrigObj SetManualMode 0x4b7510: GetNextTube (header inline) not inlined here; open-coding it or IsSternTube: worse.
* MisContacts GetContact 0x4b4120: result-local form worse; the original's tail call jumps to the function entry (params
  stored to their slots), ours loops after the hoisted global loads. Open.
* SM_Mission CIsContactTarget::Execute 0x4c9e90: lo/hi before Assign, hi first, separate subs, copies: 32 bytes.

## 2026-11-10 second sweep (helper hA2)

Kept (behaviour-neutral, no logic changes; sh3recheck 0 losses after each, sh3match run):
* MissionGenerator IsGroupAcceptable 0x4bc6b0 (2 -> MATCH): the leader test goes through an inline
  `IsSmallShipUnit(CUnit* u)` helper (reads `u->m_eType` twice); the helper's pointer parameter copy gives the
  leader load the original's eax. FITTED. Writing the two compares out inline (no helper) stays at 2 bytes, as
  do a `CUnit*`/`int` local, a `const long&` helper (21) and a group-pointer helper. MissionGenerator 14 -> 15/21.
* MisFight CGunCrewTask ctor 0x4c2200 (37 -> MATCH) and Start 0x4c1700 (62 -> MATCH): the ten ints +0x10..+0x34
  are two five-int groups (deck gun, AA guns) of a new `struct SGunSettings { m_nMode, m_nRange, m_nTarget,
  m_n0c, m_n10; SGunSettings() { Init(); } void Init() {..} }` in MisFight.h (members `m_deck`, `m_aa`); the ctor
  initialises them through the inline ctor (no init list), Start calls `m_deck.Init(); m_aa.Init();`, and the
  two float triples are zeroed by an inline `Zero3(float*)` (`v[0] = v[1] = v[2] = 0`). The inline calls are
  what give the original's store/push interleaving ([0],[4],[1],[2],[3] per group, the Assign pushes between the
  stores). OnMessage/DeckGunAim/AAGunAim/DeckGunFire/ComputeDeckGunAim/AAGunFire now use `m_deck.x`/`m_aa.x`
  (same offsets; no other TU references these fields). FITTED. sh3recheck of MisFight and all MisFight.h users
  (Dials, Menu, NavMap, RadioReports, CampaignRadioMessages, Game): 0 losses.
* MisFight CheckGunTarget 0x4c2310 (11 -> MATCH): `float bearing = BearingTo(..); bearing *= 0.017453292f;`
  (two statements: the list load moves above the fmul) and `SGunCtl* g = n->m_pGun;` in the loop (gun in ebx,
  bearing in ebp). FITTED. MisFight 94 -> 97/110.
* MisSelection Update 0x4b8920 (4 -> MATCH) and Selection_GetWorldPos 0x4b8b10 (29 -> MATCH): the operand the
  original loads first in a float sum is a `double` copy: `{ double t = pos[k]; p[k] = t + off[k]; }` and
  `{ double o = org[k]; out->m_x = (v[k] + o) * 10.0; }` (x and z only). cl commutes `a + b` of two float
  memory operands freely; a double local is loaded first (same family as hB's `double z = proj->z`, item 47).
  FITTED. MisSelection 16 -> 18/18.
* MisUnitsConfig CGunTargeting::UpdateTarget 0x4bc120 (5 -> MATCH): the holder chain as one local
  `char* h = *(char**)(*(char**)((char*)n + 0xc) + 0x2c);` then `(*(sRuntimeInstance**)(h + 0x20))->FindByID`,
  and `m_pTarget = locked;` after the `if (locked != m_pTarget)` block (the original's `je` goes to the store;
  storing the equal value is a no-op, so no behaviour change). FITTED (the local). 55 -> 56/59.
* SM_Mission CIsContactTarget::Execute 0x4c9e90 (32 -> MATCH): `float lo, hi;` declared at function scope
  (assigned 0 in the loop): lo takes the local slot, subs the dead `args` slot, as in the original (item 48).
  FITTED. SM_Mission 3 -> 4/5.

Dead ends (do not repeat):
* MissionGenerator PlaceNear 0x4bc9f0 (6): 0..63 typedef pin before the includes is flat (not an ordinal tie);
  CEarthCoords cast/ref, double locals, `&p` pointer, inline setter helpers (CUnit*/CEarthCoords&, pointer,
  by-value doubles, reversed params): all 6.
* MissionGenerator IsGroupAcceptable (before the fix): 0..63 typedef pin before the includes flat; `else`,
  `||` forms, `return !(..)`, leader local at the top (49), `int ty` (28).
* MisUnitsConfig OnUnitDestroyed 0x4bb740 (10; tonnage/cause trade ebx/ebp): `int c = cause` copy, long
  tonnage, SPlatformInfo* local, ternary/if-else killerUnit (65), per-branch RegisterKill (64). A volatile dummy
  reference to cause or tonnage changes 22-185 bytes: not a +-1 tie.
* MisContacts CSubTargeting ctor 0x4b4bd0 (12): mission/p copies at the top, Init-arg copies, `this->Init`,
  m_pScene first, init-list forms (12/41/50).
* MisContacts UpdateContact 0x4b3710 (8): the eax/ecx/edx rotation of the unit/type/side/count temps after the
  m_newFlags update is a one-step shift (ours eax,ecx,edx / original ecx,edx,eax); not tried further.
* MisEvTrigObj SetBearing 0x4b6510 (33; original 136 bytes with `fxch; fadd st(1)` and adj popped last):
  `m_fAoB += adj` / `m_fAoB = m_fAoB + adj` / `adj + m_fAoB`, add before the bearing store, a double copy of aob
  (31), inline `AddD(float, double)` / `(double, float)` / `(float&, double)` / long double (31, faddp). The
  popped operand is adj, i.e. item 32 says adj is a double, but a double adj loads qword constants (hA).
* MisFight Turn 0x4c2740 (38): an inline `TurnHelm(CCrewAI*, float)` per branch (59), `rate = -rate` in the
  argument with an early return (51).
* MisFight CGunCrewTask Start: union-with-array and plain int-array loops give 54; the two Init calls are needed
  (a loop over m_p[k].Init() gives 49).

## 2026-11-10 third sweep (helper hA3)

Kept (sh3recheck 0 losses before/after each, sh3match run; one logic fix, marked):
* MissionGenerator PlaceNear 0x4bc9f0 (6 -> MATCH): the unit's x/z written through a pointer,
  `double* d = &unit->m_dX; d[0] = p.m_dX; d[1] = p.m_dZ;` (m_dZ is the next double). The unit load then
  comes before the `fld` as in sh3.exe (item 49's pointer form, here for a load the original schedules
  *earlier*). FITTED. A `CUnit*&`, `CEarthCoords&` of p or of `*unit`, `p` through a pointer, a chained
  assignment: all 6. MissionGenerator 15 -> 16/21.
* MisFight Turn 0x4c2740 (38 -> 10): two SetRudder calls (sh3.exe's shape) with the negated arm through a
  reference: `if (speed > 0) { float& r = rate; r = -r; helm->SetRudder(0, r, 0); } else helm->SetRudder(0,
  rate, 0);`. The reference keeps the store to rate and its reload (`fstp [esp+8] / mov eax,[esp+8]`) and
  stops cl hoisting the helm loads above the branch (the plain two-call form gives 51). FITTED. Left: the
  helm vptr load (`mov edx,[ecx]`) comes before the rate store in sh3.exe.
* MisFight Attack 0x4c2440 (53 -> 50; **logic fix on NaN**): the depth window test is
  `if (!(depth >= lo && depth <= hi)) return;` (sh3.exe: `test ah,1 / jne` and `test ah,41h / jp`, i.e. a
  NaN depth returns); the old `if (depth < lo || depth > hi) return;` went on with a NaN depth. The
  register rotation from 0x64 on is still open.
* MisFight RandomizeAimError 0x4c1d60 (151 -> MATCH): the inline RandomBetween tests `if (lo >= hi) return
  hi;` (the operand order of the out-of-line RandomFloat 0x417ee0) instead of `if (hi <= lo)`. Same test
  (NaN included); the operand cl loads first decides the fld/fcomp orientation, how the per-call copy of
  `-range` is made (fld/fst instead of mov) and which stack slot it gets. MisFight 97 -> 98/110.
* MisEvTrigObj SetManualMode 0x4b7510 (102 -> MATCH): sh3.exe open-codes GetNextTube(-1) in the auto
  branch: `for (int t = 0; t < GetTubeCount(); t++) if (m_nSelected & (1 << t)) { m_nSelected =
  IsSternTube(t) == 0 ? 1 << t : 1; break; }` (same result: the first selected tube, no store when none).
  Both branches then start with the m_pTubes load, which cl hoists (tube system in esi, this in edx).
* MisEvTrigObj Solve 0x4b63d0 (257 -> MATCH; **header**): CTDC::GetNextTube is no longer an inline body in
  MisEvTrigObj.h but a declaration, defined out of line in MisEvTrigObj.cpp at its annotation (0x4b60c0, one
  line, the comment line it replaces; MisEvTrigObj.h is included by MisEvTrigObj.cpp only, the other
  mentions are comments). The header inline was never inlined; its COMDAT was compiled after its callers,
  so cl assumed the call clobbers the x87 stack and spilled gyro to a new frame local. With the plain
  function compiled first, cl keeps gyro on the x87 stack across `GetNextTube(-1)` and homes gyro2 in the
  dead `force` slot, as sh3.exe. MisEvTrigObj 69 -> 71/72.
* MisContacts TargetWithDeckGun 0x4b47b0 (157 -> MATCH) and TargetWithAAGun 0x4b48c0 (159 -> MATCH): the
  view is read before the range call: `SContactView* view = g_pSubWeapon->m_pSelection->m_pView; if
  (!CanTargetWithGun(view, c, CCrewAIConfig::GetCannonSelectionRange()))` (item 47's "argument evaluation
  order shows a local"; the local is on the `if` line, so no line moves). MisContacts 63 -> 65/71.
* MisUnitsConfig DistanceToPlayer 0x4b9c20 (209 -> MATCH): no `CUnit* p` local; `m_pPlayers[i]` at each use
  (`if (m_pPlayers[i] && !(d < UnitRange(unit, m_pPlayers[i]))) d = UnitRange(unit, m_pPlayers[i]);`). With
  the local cl CSE'd the second inline distance into frame temps (frame 0x14, ebp frame); with the array
  reads it recomputes it on the x87 stack (no frame), as sh3.exe. MisUnitsConfig 56 -> 57/59.

Dead ends (do not repeat):
* MisContacts UpdateContact 0x4b3710 (8, eax/ecx/edx rotation after m_newFlags): inverted `if (!identified)`
  (565), ternary m_type (581), `else if` 0/100 arms (545), `int* ts = &c->m_type`, `SContactUnit*& u`,
  `unsigned int* nf = &m_newFlags`, `m_newFlags = m_newFlags | ..`, an `old ^ flags` local, identified after
  the m_pUnit store, inline helpers for the m_pUnit store and/or the type/side pair (by value; 9 with the
  line shift), `int t = type` and unit copies, `sUnitContact*& cc` (1081): all 8 or worse.
* MisUnitsConfig OnUnitDestroyed 0x4bb740 (10): inline helpers for the tonnage (10), the message post (101),
  the killer lookup by value (60) / by reference (10), combinations (101-111).
* MisContacts CSubTargeting ctor 0x4b4bd0 (12): `void** m = &m_pMission; m[0] = ..; m[1] = ..` (one or two
  lines), `void*& m`, a `SMissionScene** s` store, `CSubTargeting* t = this`, inline helpers (CSubTargeting*
  or void** parameter): all 12.
* MisEvTrigObj SetBearing 0x4b6510 (33): adj as a ternary, adj from an inline `Wrap(float)` (if/else or
  early returns; adj local, `aob + Wrap(aob)`, `Wrap(aob) + aob`, `m_fAoB += Wrap(..)`): 33 or 74-78.
* MisFight Turn 0x4c2740 (10 left): the reference as `float*`, at function scope, in the argument (`r =
  -r`, `(r = -r, r)`), store or read only through it, a `SHelm* h` local before or after it, `rate *=
  -1.0f` (50), inline helpers `Rudder(SHelm*, float)` / with the negation / `float&` (51): all 10 or 51.
* MisFight Attack 0x4c2440 (50 left, rotation): inline accessors for the unit sim pointer (CSE, 608+), a
  `float t = m_n10` in case 2 (560), split `||` arms (525), `Reset(); return;` for the gotos (606).
* MisFight CWeaponStations::Aim 0x4c1100 (222, block order): auto-fire with its own `m_fDirection = 0;
  return;`, the two arms as separate `if`s, the manual arm with its own tail: 222-244.
* MisContacts GetContact 0x4b4120 (132): the tail call through g_pContactsMgr (138), `from = 0` in the
  argument, `c = GetContact(0, 0); return c;` (133).

## 2026-11-10 third sweep (caller): MisSelection emission order (open)
* MisSelection (18/18) still fails fullcheck: sh3.exe has ??_GSelNode/??_GSelEntry after GetPart and ??_GSelTarget after
  GetWorldPos, i.e. everything after GetPart is end-phase (cl-emission-order.md case (b)), with ??_GSelTarget later in the
  sweep than the other two. A probe with a late inline used by AddObjectTree, Update, GetWorldPos, Set and SelectPart reproduces
  the first part (??_GSelNode/Entry right after GetPart) but ??_GSelTarget then heads the end phase with them. Also tried:
  `inline` ~SelTarget or ~SelEntry, an explicit (virtual) ~SelNode in MisSelection.h, a /Yu MissionBase.h PCH (defers
  Selection_AddPoints, which sh3.exe compiles in place). No change kept.

## 2026-11-10 fourth sweep (caller)
* **MisConsole passes fullcheck** (12/12, order and span). FITTED, emission order only (code unchanged):
  * `#define KERNEL_DEFER_OPERATORS` on line 1 and `#include "../Kernel/EngOperators.h"` on line 4, after MisConsole.h (the
    GroupComStatus precedent): every `??_G` and Init (`new`) wait for the operators and form the end phase after Shutdown, as
    in sh3.exe.
  * CMisConsole's ctor and dtor are declared in the class (MisConsole.h, same line count) and defined `inline` on line 55
    of MisConsole.cpp, before Shutdown. In the class they were compiled at the header and emitted the CMisConsole / IInit
    vftables there, which pulled IInit::vf01 (0x4c9a40) to the front; at line 55 vf01 lands between
    CMinSpawnRadiusCmd::Execute and Shutdown as in sh3.exe. Both are needed (each one alone still emits a vftable early).
* MisSelection emission order (still open, analysed): sh3.exe's end phase is ??_GSelNode, ??_GSelEntry, AddObjectTree,
  Update, GetWorldPos, ??_GSelTarget, Set, SelectPart, so ??_GSelTarget is deferred at an IL position after
  ~SelTarget (0x4b8bb0's source position), not after its out-of-line ctor 0x4b8600 (which compiles in place early and is
  the rule's first vftable user). No source form found that keeps the ctor early and moves ??_GSelTarget's IL past
  GetWorldPos.
* MisFight Turn 0x4c2740 (10): the `(float)(d * 3.0f)` cast is not redundant (without it cl folds the two constants: 94
  bytes); `rate = -rate` / `-rate` in the argument without the reference: 75. Left as is.

## 2026-11-10 fifth sweep (caller): MisSelection passes fullcheck
MisSelection 18/18 MATCH, now in sh3.exe's order (??_GSelNode, ??_GSelEntry, AddObjectTree, Update, GetWorldPos,
??_GSelTarget, Set, SelectPart after GetPart). Code unchanged; FITTED emission order (cl-emission-order.md "InOutCmd and
MisSelection"); AddPoints' `__LINE__` (164) kept by dropping 6 of the blank padding lines before it.
* `~SelTarget` is defined (one line) right after the ctor 0x4b8600, before `Selection_OnTargetDeleted`, which it calls
  (forward-declared): the natural ctor/dtor pair. It is then deferred with an early list position, so end sweep 1 skips
  the waiting `??_GSelTarget` and compiles `~SelTarget` (a dead copy); `??_GSelTarget` comes in sweep 2. The 0x4b8bb0
  annotation stays where `~SelTarget` was, as a marker for `??_GSelTarget`.
* Selection_Set and SelectPart are defined before AddObjectTree (forward declaration added): they call AddObjectTree /
  Update, so they are deferred ahead of them and retried in sweep 2 after `??_GSelTarget`.
* AddObjectTree and Update/GetWorldPos reach the scene node through two inline accessors defined at the end of the file,
  `SelPointSetOf` (the FindByID of the point set) and `SelWorldMatrix` (node + 0x6c), so they are end-phase functions
  behind `??_GSelNode`/`??_GSelEntry` (the fourth sweep's late-inline probe, now with real code). In Update the accessor
  is used for the VectorInverseTransform argument only: at the TransformPoint argument it costs Update's MATCH (92
  bytes: the inline's by-value copy changes the registers, item 20 rule 4).
Dead ends: a /Yu MissionBase.h PCH (defers AddPoints and AddObjectTree; with `new(__FILE__, __LINE__)` in AddPoints
nothing is deferred), the late inline in `~SelTarget` (it then waits until GetWorldPos, but Set/SelectPart stay in
sweep 1 unless moved), moving Set/SelectPart alone (??_GSelNode/??_GSelEntry then follow GetWorldPos).

## 2026-11-10 fifth sweep (helper hA5): MisFight Turn 0x4c2740 (10, unchanged)
Not ordinal (0..63 sweep flat at 10). Lead: sh3.exe's then-arm is exactly the single-call join block (helm chain, rate
reload, push, call) scheduled with fld/fchs/fstp, i.e. `if (speed > 0) rate = -rate; helm->SetRudder(0, rate, 0);` with
the tail duplicated; written so, cl does not duplicate it (38 bytes, but 68 instructions as sh3.exe). Dead ends at 10:
`r = -rate`, a `float neg` with a reference, `SHelm* h` after the negation, return in the then-arm, `r = -r + 0.0f`, casts
(`(float)-r`, `(float)r`, `-(float)r`, `(float)-(double)r`), rate as `float&` bound to d, `(float)` on d / the +-360
updates / the whole rate expression, the reference at function scope, `&& (r = -r, true)`, SetRudder(int,int,int) with
`*(int*)&rate`. Worse: `(float&)rate`/`*&rate`/`*(float*)&rate` (51), `SHelm*&` (63), `r * -1.0f` (62), swapped arms
(57), switch (88), single-call forms (38-46), ternary argument (59), return instead of else (51).

## 2026-11-10 sixth sweep (helper hB6): MisFight EvaluateTarget / Aim
MisFight.cpp 98/110 -> 99/110 (sh3recheck: 0 losses; Mission unit tests 0 failures). Line count unchanged (2789).
* CWeaponStations::Aim 0x4c1100 **MATCH** (222 -> 0, 261 -> 237 bytes): the turn-off path is an early return before the
  firing code: `w = sel != -1 ? Get() : 0` as if/else, `if (!w || !w->m_bManned || !(sel in range && enabled)) {
  SetActive(0); if (w) w->m_bManned = false; m_b2c = false; return; }`, then the manned path ending in `m_fDirection = 0`.
  Same behaviour. cl then places the turn-off block between the auto-fire return and the manual-fire block, as sh3.exe.
  The annotation is now `// FUNCTION:` (it was spelled to be skipped).
* CWeaponStations::EvaluateTarget 0x4c07a0 (STUB; 1981 -> 1149 byte diffs, similarity 0.12 -> 0.45, 2248 -> 2089 bytes,
  sh3.exe 2081). **Logic fixes** (each read from the disassembly; the 2026-11-04 audit had the compares inverted):
  * cover is clamped from *below*: `if (cover < m_fMinCover) cover = m_fMinCover;` (0x4c08f8 `fcomp [ebx+0x124]` /
    0x4c0900 `test ah,5; jp` skip = false branch of `<`); same for the ship loop's ocover (0x4c0d38/0x4c0d40, +0x18c).
    Fields renamed m_fMinCover / m_fMinCover2 (TU-local SShipCtl view).
  * the arc test returns false when `fabs(AD(right,left) * halfWidth / arc) < drop` (0x4c0c27 `test ah,5; jnp 0x4c0946`
    = the return-false block); the source returned false on `!(x < drop)`. Same for the final `aim < drop` (0x4c0e74/77).
  * ship loop: `along >= range -> continue` (0x4c0d0d `test ah,1; je` next: NaN along is processed), was `!(along < range)`.
  * bearing/elevation arc counts <= 0 return false (0x4c09e4 / 0x4c0a2f `jle 0x4c0946`); the old `if (i == n)` form
    continued for a negative count. Both loops are `goto` exits now.
* Shape fixes (all FITTED where noted): no `own` local at function scope (m_pCtl read at each use: w/this/tgt get
  esi/ebp/ebx as in sh3.exe); `float* op = m_pCtl->m_vPos` for the dir subtraction (sh3.exe `add eax,0xb0`; FITTED);
  the elevation range test reads `w->m_fElevation` (not the `elev` copy) -- this alone fixed the register ranks;
  `goto` loop exits (no unrolled elevation loop: cl unrolls `break` + `if (i == n)`); the bearing arcs walked with
  `arcs++` (pointer IV); `v = bottom` before `spread = cover` (spread then lives in memory); the two elevation clamps as
  `__forceinline ClampET` (FITTED stand-in for the inlined Clamp 0x4c0700, which this TU defines after the function:
  by-value copies of the limits as in sh3.exe; plain `inline` is not inlined); the group test as four `if (..) return
  false;` (sh3.exe's return block follows the group-3 test); in the ship loop `SShipCtl* own = m_pCtl` before the loop and
  `CEarthCoords* ou = other->m_pUnit` (edi, reused for AngleTo).
* Left (measured): frame slot layout (elev, full, from/to 4..0x18 off); the deck arm: sh3.exe loads deck before the
  `bottom <= min` branch in both arms and tail-merges `+ bottom` (ours commutes `deck + bottom`); from/to are kept in
  esi/edi across the two traverse IsAngleBetween calls (ours reloads the address-taken locals); own is loaded after
  GetTargets (ours before the call); 1/arc: ours multiplies by a CSE'd reciprocal, sh3.exe divides twice; the oslope
  product order (sh3.exe ocover*k*range*inv with k stored first).
* Dead ends (do not repeat): an inline `InElevArcs` helper (smaller, 2028 B); `while` loop; a flag (`ok`) = goto;
  `ClipArcET` inline/forceinline helper for the traverse clip (worse); `float fr = from, tt = to` copies (frame shifts);
  `cover / range` / `ocover / along * range / range` division forms (frame +4, worse); `(double)` casts or a double local
  for ocover/halfWidth factors; `bottom + deck`, `v += deck`, `v = deck; ..; v += bottom`, a ternary arm, a `float dk`
  copy (a `double dk` copy loads deck first but turns 0.2f into a double constant: wrong); `own` after GetTargets as a
  separate statement (cl hoists the load above the null test).

## 2026-11-10 seventh sweep (helper hA7)

Kept (behaviour-neutral, no logic changes; sh3recheck Mission + sh3commands 0 losses before and after; line counts unchanged):
* MisFight CWeaponStations::EvaluateTarget 0x4c07a0 (STUB, 1149 -> 808 byte diffs, 32 -> 27 reloc errors, similarity
  0.45 -> 0.61): the arc width is written as `(slope * 2.0f)` at both uses instead of a `float arc` local. With the named
  local cl turns the two `/ arc` into one `1/arc` reciprocal and two multiplies (and reassociates `AD * hw * (1/arc)`);
  with the repeated expression it keeps two `fdiv [esp+0x2c]` (the CSE'd product stored once), as sh3.exe at 0x4c0c1b and
  0x4c0e66 (also the `fmul hw` before the fdiv at the first site). From 0x5c6 to the end the code now lines up with
  sh3.exe. FITTED spelling (a comment line replaces the `arc` declaration).
* MissionGenerator AddPlayerSubs 0x4bd4c0 (STUB, 84 -> 7, 3 -> 1 reloc errors): in the shuffle, `uc->m_dZ = z;` before
  `uc->m_fHeading = h;`. sh3.exe then copies the heading as an int through a spill slot (`mov edx,[ua+0x78]` ...
  `mov ecx,[esp+0x18]; mov [eax+0x78],ecx`) as written. Left: one delayed `fstp [esp+0x1c]` (b) after `mov edx,[ebp+0xc]`
  at +0x264 (the sh3.exe-wide "late fstp" family, see the sh3commands section). Statement order only.
* MissionGenerator IsNearShallows 0x4bcbb0 (STUB, 150 -> 24, 5 -> 0 reloc errors): no `zRow` local, `double z = i +
  baseZ;` in the inner loop (cl hoists the sum itself; z then stays on the x87 stack for the wrap tests: `fcom` on st(0),
  no reload). Code identical to sh3.exe now; the 24 bytes are frame displacements (sh3.exe's frame is 8 bytes smaller
  and uses one fild slot [esp+0xc] for both i and j). Same values, no behaviour change.

Dead ends (do not repeat):
* EvaluateTarget: `/ (slope * 2.0f)` at one site only (814/917), `(halfWidth / arc)` grouped (1074), `arc = slope + slope`,
  `float &` / `float *` to arc (1149). Bearing-arc loop preheader (sh3.exe loads m_pBearingArcs after the count guard):
  `for (i = 0, arcs = ..)`, `for (arcs = .., i = 0)` (808, unchanged), an element pointer per iteration (1342), an
  `if (count > 0)` guarded init (1337). Frame (dir at 0x48 vs 0x4c, `full` at 0x57 vs 0x43) and the deck arm not retried.
* IsNearShallows frame: z before x (176), `zRow` + `z = zRow` with z first (173), baseZ/baseX declaration order (28),
  offX/offZ and the four ints declared in other orders (24), `int i, j` at function scope (24). With zRow kept: `zRow +
  0.0`, `zRow * 1.0`, a ternary wrap, z declared outside the inner loop, `*&zRow`, `baseX + j`: all 150; static helpers
  W::X/W::Z for the wraps (90/170).
* AddPlayerSubs shuffle: h read first (158), `x, h, z` read order (115), `float h; h = ..` (84). The late `fstp b`:
  `AddAngles(AddAngles(..), heading)` nested (937, the outer argument is then evaluated first); probes (build/sw7/hA/p8.cpp:
  `b = AddAngles(b, group->m_pLeader->h)`, a second local, an `L*` local) always store b right after the call.
* CreateAirStrike 0x4bee70 (123): sh3.exe duplicates offX on the x87 stack (`fld st(0)`) and stores offZ (`fst
  [esp+0x3c]`) as soon as it is computed, then multiplies k by the memory offZ. Separate dx/dz locals (149), a `len`
  local, `offX * k`, double dy, reversed sqrt sum (all 123), an `off[2]` array (180).

## 2026-11-10 seventh sweep (caller): TObjectCreator pair order in MisNet and MisContacts
* MisNet.cpp and MisContacts.cpp define `MSGNET_CREATOR_GETCREATOR_FIRST` (line 2; IMessageNet.h opt-in, ENGINE_HEADERS.md):
  GetCreator is then emitted before GetName, as every sh3.exe creator. MisNet 260/260, order breaks 60 -> 47 (the generated
  annotation table rebuilt with mission_tailbind.py's logic from a fresh object); MisContacts 65/71, 12 -> 11 (its two creator
  annotations swapped). The remaining MisNet breaks are the creators' position in front of the Init functions.
* vftable_check.py on fresh MisNet / MisUnitsConfig objects: 0 wrong slots.

## 2026-11-10 eighth sweep (caller): near misses, measured (no source change)
* **AddPlayerSubs 0x4bd4c0 (7, unchanged), the late-fstp family.** What the six sites share (AddPlayerSubs 0x4bd724, ExecuteCmd
  0x51276c/0x512f48/0x51303c, scene CGameSim::Message 0x4da0da, BezierPatch 0x5072ba): the float call result is stored with
  `fstp dword [slot]` and the next use reads the same slot into an integer register (`mov r,[slot]`: a float pushed from memory,
  `*(int*)&f` passed or returned). In ExecuteCmd and scene the slot is a parameter's home (p1). Code before the call is identical
  in ours and sh3.exe at every site. Probes (build/sw8/pf, p1-p8): cl 13.10 delays the fstp behind the next independent integer
  load **when an x87 store to ordinary memory (a global, `p[0]`, a spilled float local) is the last x87 instruction before the
  call in the same block** (d2/d3/d5/b9-b11: `call; mov eax,[g]; fstp b`); an outgoing-argument `fstp [esp]`, a stored-and-reloaded
  temp (inline by-value parameter), an intervening call or an `if` between store and call give the immediate fstp (c1-c5, e1-e5,
  f0-f4). None of the six sites has such a store before its call, so this trigger does not explain them. In the real TU, no
  change for: inline `Turn(b, group)`-style helpers (four parameter shapes), AddAngles `inline` / `noinline` / `noinline inline`
  / undefined in the TU, `float b = (float)(..); b = AddAngles(b, -45)` (7) and two forms with an `a` local (330).
* **IsNearShallows 0x4bcbb0 (24, unchanged): sh3.exe's frame stores baseX/baseZ in the copy `c`'s m_dX/m_dZ slots.** The
  sh3.exe offsets (c's vptr [esp+0x28], m_dX +0x30, m_dZ +0x38; baseX read from [esp+0x30], baseZ from [esp+0x38]) say the
  bases overlay c. Writing them as `c.m_dX = ..; c.m_dZ = ..;` gives sh3.exe's frame (sub esp,0x3c and every slot through
  +0xe2, the shared i/j fild slot included), but c is address-taken (NormalizeCoords' this), so cl no longer hoists `i + c.m_dZ`
  out of the inner loop (173). With an explicit `double zRow = i + c.m_dZ;` in the outer loop and `double z = zRow;` the code is
  identical through +0x120, where cl reloads zRow for the z wrap tests instead of keeping z on the x87 stack (127). Same 127:
  `z = z - K`, testing zRow, `zRow` const / assigned / `c.m_dZ + i` / through a pointer, z declared outside the inner loop;
  worse: the z wrap inside the declaration line, z declared before x (182), baseZ as a separate local with c.m_dX (31) or
  with zRow (160). No change (24): inline `D(int, double)` / `const int&` helpers for both sums, `(double)` casts, an `int k`
  conversion copy, a `long i`, an `int ij[2]` counter, c in a `{}` block. Lead: a form that keeps the hoisted row value on
  the stack with the bases in c.
* **TObjectCreator position (MisNet, MisContacts, SaveMsgs): not changed.** SaveMsgs' sh3.exe order (Menu/TU_MAP.md, same
  section) shows the Serialize functions *after* SaveMessages and the creators' CreateObject, i.e. deferred, while ours compiles
  them in place right after OnSend; see the Menu map for the reading.

## 2026-11-11 ninth sweep (helper hA9)

Match counts: MisContacts 66 -> 69/71, MisFight 99 -> 100/110, CampaignRadioMessages 10/14, MissionGenerator 16/21
(sh3recheck: 0 losses; full sh3recheck after the TVector.h / CampaignRadioMessages.h changes: 0 losses).
Kept (no behaviour change unless stated; line counts unchanged):
* MisContacts CSubTargeting ctor 0x4b4bd0 MATCH (12 -> 0): m_pMission/m_pScene stored right after g_pSubWeapon (FITTED order).
* MisContacts GetContact 0x4b4120 MATCH (132 -> 0): one result variable `c = 0` returned at the end; case 2 is
  `c = GetContact(0, 0); break;` (sh3.exe 0x4b4194 rewrites the arguments and jmps to the entry: a sibling call, the
  `return GetContact(0, 0)` form becomes a loop back to the switch with the globals hoisted); case 3 is an if/else-if/loop
  chain ending in one `return c ? c : g_pOwnContact;` (0x4b41dc, the shared tail sh3.exe jumps into).
* MisContacts UpdateClosest 0x4b2f80 MATCH (280 -> 0): `sUnitContact* own = g_pOwnContact; int ownSide = own->m_side,
  side = c->m_side;` once per contact (sh3.exe 0x4b3022 keeps own in ebp for the side test and both FastDistanceTo calls),
  and the side test is `if (!((ownSide == 2 && side == 1) || (ownSide == 1 && side == 2))) continue;` (je past the skip).
* MisContacts UpdatePlayerContact 0x4b3490 MATCH (159 -> 0): the dir copy goes through `float* d =
  g_pOwnContact->m_samples[0].m_dir;` (sh3.exe 0x4b35bd: one pointer for the three stores; its dead `add eax,0x58` is d).
* MisFight CanAttack 0x4c1480 MATCH (234 -> 0): the engines[0] test reads the unit through the re-read handler chain
  (sh3.exe 0x4c15b0 tests [chain+0x2d4], the body uses the spilled u), and `engines` is declared before u (FITTED order).
* MisFight CSpeedTask::Execute 0x4c3c40 (386 -> 36, size 561 -> 572 = sh3.exe): `if (secs <= 30) PlayCrewSound(7); else
  goto lost;` (sh3.exe 0x4c3e49 ja to lost; the (7) call is tail-merged into the (6) one, so the existing-target branch
  lands after the loop as in sh3.exe), and the slot test reads `m_pOwner->m_pWeapons` directly with `w` assigned after it.
  Left: the BearingTo from-pointer is ecx in sh3.exe, eax here (cast forms, `ai->m_pos`, a heading local: no).
* MisFight SelectTargetInSights 0x4c2ab0 (385 -> 254, size = sh3.exe): `CCrewAI* ai = m_pOwner;` per contact (kept in esi
  across the calls, CrewUnit(ai)), and `(float)pos.DistanceTo(..) >= range` (FITTED: sh3.exe 0x4c2bc6 `fcomp [range]` on
  the call result; the plain double compare loads range first). Left: the CEarthCoords copy's double vptr store.
* CampaignRadioMessages Load 0x4c8940 (1125 -> 890, 1442 -> 1167 bytes; sh3.exe 1232): the two search loops leave by
  goto (item 65): `if (c && ..) { if (g_szRadioLine[i] == '#') goto next; break; }` (sh3.exe 0x4c8a33 re-reads the char,
  no i < 0xffff test) and the 8th-token loop `goto found;` with `continue;` after it (0x4c8ab7); cl no longer unrolls
  them 5x. NotBefore (CampaignRadioMessages.h, only this TU) takes the message pointer (FITTED: sh3.exe re-reads m's
  fields every iteration, 0x4c8cba) and ends `if (.. >= ..) return true; return false;` (jge to the insert).
  Left: sh3.exe keeps k and the size in memory and this spilled; the fopen-failure path has its own epilogue.
* MissionGenerator PickTargetGroup 0x4bdc30 (2566 -> 2503): lib/include/TVector.h `TVector(long)` now stores
  `m_grow = 16; m_size = 0;` before `m_capacity = capacity;` (sh3.exe 0x4bdc59..0x4bdcf6 stores grow, size, cap for all
  five inline ctors; the out-of-line SimData StdAfx instance 0x10015830 still MATCHes, its scheduler puts cap first anyway).
Dead ends (do not repeat):
* Generate 0x4be820 (232, a 2-byte shift from `add edx,[minute]` vs ours `mov edx,[minute]` early): start/end/hour/
  minute/date at function scope, declaration orders, `minute + hour * 100`, `100 * hour`, an `int t` local, tz inline or
  int, `while (endDate > ..)`, while(1)+break: all 229-335.
* UpdateContact 0x4b3710 (8): m_pUnit store before old/identified, identified early or removed, `(flags ^ old)` forms.
* ReportContacts / UpdateRadioReports (274/427): IsInTimeWindow(group->m_pLeader), no leader local, one `unit` variable
  for both loops: all unchanged.
* AddEscorts / PickTargetGroup / UpdateAirStrikes / Load: sh3.exe never keeps a TVector's size/capacity in a register
  (reloads around every push_back), ours does. TVector::resize declared only (not defined): AddEscorts 1336, PickTarget
  2317, Load 828, UpdateAirStrikes 2320, but AddPlayerSubs 7 -> 1324 and CreateAirStrike 123 -> 293, so resize is visible
  in the original TU; not the lever. Load: `int n = m_msgs.size()` bound (code-identical).
* SelectAttackTarget 0x4c4490 (497): `CEarthCoords pos = ..`, `pos; pos = ..` (worse); SimData.h implicit CEarthCoords copy
  ctor (no change anywhere).

## 2026-11-11 tenth sweep (helper hA10)

MisFight 100 -> **102/110** (sh3recheck MisFight: 0 losses before and after; Mission unit tests 0 failures; vftable_check
on MisFight.obj: 0 wrong slots). Line count unchanged (2789). No logic changes, no header changes.
* CSpeedTask::Execute 0x4c3c40 **MATCH** (36 -> 0): the heading argument reads the unit as
  `(SUnitSim*)((void**)m_pOwner->m_pHandler)[0x84 / 4]` instead of `CrewUnit(m_pOwner)`. The inline's by-value
  parameter copy is an extra IL temp (item 20 rule 4) that rotated the scratch registers by one step (BearingTo's
  from-pointer eax instead of sh3.exe's ecx, and the loop's slot-test chain).
* SelectTargetInSights 0x4c2ab0 **MATCH** (254 -> 0) and SelectAttackTarget 0x4c4490 (497 -> 23, size 618 -> 601 =
  sh3.exe): **the single vptr store of the CEarthCoords copy.** Measured (probes build/sw10/hA/p_copy*.cpp, real
  SimData.h): cl drops the dead base (CTypeID) vptr store of an inlined copy ctor, and schedules the source loads first,
  only when it knows the source cannot alias the local: the source is a parameter or `this` (or their members) of the
  function that owns the local. A source reached through a loaded pointer (`m_pOwner->m_pos`, `t->m_pOwner->pos`, a
  global pointer, an inline accessor, the pointer ctor, an inline's by-value parameter) keeps both stores, whatever the
  copy ctor's form (user / implicit / pointer ctor / default + assignment); /Oa and /Ow change nothing. (A callee
  defined in the TU and not inlined also removes the store, item 65, but SelectAttackTarget passes &pos to three
  callees of three other TUs, so that is not sh3.exe's reason.) FITTED: each body after the player test is a
  `static __forceinline` helper taking the owner as a parameter (`SelectInSights(t, own, unit)`, `SelectAttack(t, own,
  side, best&, bestGyro&)`); the loops still read `t->m_pOwner` as sh3.exe does. STIS also needs `best`/`bestAngle`
  initialised before the copy; SAT needs `float gyro0, gyro1` (scalars: `float gyro[2]` made cl 8-align the frame,
  `and esp,-8`, which sh3.exe does not have), the heading unit read without CrewUnit, and `(float)(BearingTo(..) *
  k)` (item 56). Left in SAT (23 bytes): sh3.exe sinks the copy's vptr/m_fY stores below the heading chain's
  `[handler+0x84]` load; unit/heading passed as helper parameters, CrewUnit(own), `t->m_pOwner` chains: worse.
Dead ends (do not repeat):
* Execute: `CrewUnit(ai)`, `&ai->m_pos`, a heading local, `from`/`to` pointer locals, `CCrewAI*&` references, cast
  forms of either pointer (36..306).
* STIS/SAT helper forms: plain `static` / `inline` helper (not inlined: STIS becomes a 61-byte stub), helper with the
  whole body including the side test (SAT 309), `best` declared after the copy (26).
* **TVector trigger (task from hA9), measured with a header-variant runner** (build/sw10/hA/tvrun.py: a copy of
  TVector.h behind `#line 1 "../../../lib/include\TVector.h"`, included first by MissionGenerator/MisFight/
  CampaignRadioMessages, sh3match into a scratch dir; the injection itself costs one MATCH in MissionGenerator and
  CampaignRadioMessages, so compare variants with each other). Watched: AddEscorts / AddPlayerSubs / PickTargetGroup /
  UpdateAirStrikes / CreateAirStrike / Load = 1449/7/2503/2424/123/890 with the current header.
  * No effect (all identical): `m_data[m_size++] = v` in push_back, default ctor without `m_data = 0`, resize
    defined out of class (`template <class T> [inline] void TVector<T>::resize`), `m_capacity <= m_size`;
    push_back by value: 1426/7/2503/2415/123/890 (and one CampaignRadioMessages MATCH lost).
  * resize declared only (hA9): 1336/1324/2317/2320/293/828.
  * **resize `__declspec(noinline)`: 819/7/2440/2286/123/828**, no MATCH lost: the inlined resize bodies' IL (not the
    callee knowledge: ours reloads m_size after the call in every form) is what pushes the vector fields above the
    loop counter and the group pointer in the register ranks. But sh3.exe does inline resize at AddEscorts 0x4bd225 /
    0x4bd3cb (EngAlloc/EngFree inline) and calls it at 0x4bce00/0x4bce2c/0x4bd2a6, so noinline is not the original;
    not kept. Also wrong premise in the hA9 note: sh3.exe does keep vector fields in registers (AddEscorts first loop:
    escorts.m_size in edi, k in ebx, group in ebp; merchants.m_size in memory) -- it is a rank order, not "never".
* CGunTargeting::IsReloaded 0x4bc000 as `bool` (caller's lead): both sh3.exe callers (SoundCmd ExecuteCmd 0x5148a0,
  0x514aac) already MATCH through SoundCmd_decls.h's own `bool IsMuted()` view, and the callee MATCHes as `int`;
  changing MisUnitsConfig.h's declaration would change the mangled name used by Menu/Pages TUs. Not changed.
* frame_map, no split homes worth a change: AAGunFire 0x4c3880 (30/31 accesses at the original offset; the diff is
  code), ComputeDeckGunAim 0x4c1990 (20/21; ours 227 bytes short: missing code), UpdateAirStrikes 0x4bf4d0 (8/96, the
  whole frame shifted by the 0x10-larger frame).

## 2026-11-11 eleventh sweep (helper hA11)

MisFight 102 -> **103/110** (sh3recheck MisFight: 0 losses before and after; Mission unit tests 0 failures; vftable_check
on a fresh MisFight.obj: 0 mismatched slots). Line count unchanged (2789, LF). No header changes.
* CGunCrewTask::AAGunFire 0x4c3880 **MATCH** (583 -> 0, 790 -> 795 bytes = sh3.exe). Two changes:
  * **Logic fix (bit level):** the inline FastSqrt shifts the float's bits *unsigned*: sh3.exe 0x4c3ad4 `shr eax,1`
    (ours `sar eax,1`), as every other FastSqrt in the tree (ShocksCollision, Rain, ColisionableObject). Same result
    for the non-negative squared length passed here.
  * The fuze block reads m_n0c once into a block local declared *before* the unit (`SGunTargetContact* tc =
    (SGunTargetContact*)m_n0c; SCrewUnitView* v = CrewUnit(m_pOwner);`, one existing line): sh3.exe 0x4c3a62 loads
    `[edi+0xc]` into ebp before the DistanceTo call and uses it for both `tc->m_pos` and `tc->m_sample.m_dir`
    (0x4c3a81 `add ebp,0x58`); the flight time is passed straight to ComputeLead (no `t` local: sh3.exe 0x4c3a84
    `fstp [esp]` into the argument slot). With tc declared after v: 8 bytes; with the re-read m_n0c: 196 instructions.
* CGunCrewTask::ComputeDeckGunAim 0x4c1990 (STUB, 456 -> 195 byte diffs, 167 -> 96 differing instructions, 680 -> 678
  bytes; sh3.exe 907). **Logic verified against the binary with REA (Ghidra pseudocode + listing): identical, no
  missing logic.** m_deck.m_nTarget 3 sweeps with FindAirTarget (0x4c1a25 `push 0x4c17e0`), 1 with FindSurfaceTarget
  (0x4c1b9a `push 0x4c1780`), 2 aims at the near elevation with RandomFloat(-0.5, range + 1.5), every failure path
  (no list, no m_nac, no target after the sweep) and any other value use the far elevation with RandomFloat(0.2 -
  range, range + 2); result clamped to >= 1 at 0x4c1cfa. The 227 missing bytes are **cl tail merging**: ours merges
  the case-1 target block into case 3 after the callback push (and case 2's RandomFloat call + fsubr into the
  default's); sh3.exe keeps all four arms whole (only the `add esp,8` before the join is shared).
  Kept: the target block as a FITTED `static __forceinline bool AimDeckGunAtTarget(task, list, cb, aim, range&, v&)`
  (on the former blank line above the annotation) and `SAimInfoV* info = ..->m_pInfo;` read before the RandomFloat
  call (sh3.exe 0x4c1ab7 loads `[esi+0xa8]` / `[eax+0x10]` into edi before it). Each copy is now instruction for
  instruction the original's except the merge and the scheduling it causes.
* SelectAttackTarget 0x4c4490 (23, unchanged), Attack 0x4c2440 (50, unchanged): measured, see dead ends.

Dead ends (do not repeat):
* ComputeDeckGunAim, the merge (all still merged, 678-689 bytes): block-scope p/rp arrays in the macro; two helpers
  with identical bodies (one per callback); a template helper on the callback; v by pointer; `if (Aim()) break; goto
  deflt;` (682); an if/else-if chain with `goto done` (683, both spellings); switch with case 3 / case 1 falling into
  `default:` (orders 1-2-3 and 3-2-1) and separate deflt labels (682); `m_f3c = ..` in every arm with the clamp on
  m_f3c (685, worse). Case 2 / default without the `e` local or with `r = RandomFloat` first: 683-689 (the call is
  then unmerged, but the rest gets worse). Lead: what in the original IL makes the two target copies differ (cl
  merges them even with distinct inline instances and template instantiations).
* SelectAttackTarget (the vptr/m_fY stores before the `[handler+0x84]` load; also sh3.exe's BearingTo `fmul` sits
  after the RelativeBearing argument loads): heading via `SUnitSim**`, a unit local before / after the copy (34/49:
  before the copy the stores do sink, but the chain loads are hoisted to the top), a handler local, heading declared
  first, `pos = own->m_pos` copy-init, CrewUnit(own), an `own2` copy, the source passed as `CEarthCoords&` /
  `CEarthCoords*` helper parameter (first or last), an inline `OwnPos()` returning by value (in the helper and
  without it), the body without the helper (145: two vptr stores, strict order), `*&own->m_pos`, a const reference,
  own last / `CCrewAI* const`, best/bestGyro by value (42), a double heading (158); bearing: no cast (31), `bearing
  *= k` (31), a double constant (32), `aob * k` at the definition (106), a `cp` pointer, declarations split (29).
* Attack 0x4c2440 (scratch registers rotated by one from 0x64, case 2): an inline `CrewSim(ai)` (by-value parameter,
  item 20 rule 4) at one of the case-0/1 sites gives 50 -> 29..49 bytes, at two sites 152-168, at three 32-40, in
  case 2 itself 473-608; a count fit, not kept. A `float to = m_n10` copy (605), the `||` as `?:` (549).
* `(float)n` at each use (item 70) in Mission / Sensors / sh3commands: the only int-to-float local in a DIFF is Sensors
  Detect's `float t = (float)age` (written at both uses: identical code, not kept; Detect is 3299 bytes off anyway).
* UpdateAirStrikes 0x4bf4d0: ours is 3066 bytes, sh3.exe 2427 (frame_map: 8 of 96 accesses at the original offset);
  639 bytes too long, consistent with hA10's inlined TVector::resize bodies; not attempted.

## 2026-11-11 twelfth sweep (helper hA12)

MisFight 103 -> 103/110 (sh3recheck MisFight: 0 losses; Mission unit tests 0 failures; vftable_check on a fresh MisFight.obj:
0 mismatched slots). MissionGenerator unchanged (16/21). Line counts unchanged (MisFight 2789 LF). No header changes, no logic changes.
* **TVector decision (task from hA9/hA10): TVector.h is not the lever; unchanged.** sh3.exe disassembly per push_back site,
  inline (EngAlloc/EngFree body) vs `call 0x491f00` (resize) vs `call 0x492a00` (out-of-line push_back):
  * AddEscorts 0x4bcd60: first `for` merchants/escorts call resize (0x4bce00/0x4bce2c), the merchants `while` after it inlines
    (0x4bd225), the straight-line `escorts.push_back(group->m_pLeader)` calls (0x4bd2a6), the escorts `while` inlines
    (0x4bd3dc). That is exactly codegen-recipes item 12 (inline only inside a loop after a completed full `for`), and **ours
    already has the same pattern at every site** (listing: resize calls at source 388/390/445, EngAlloc inline at 438/459).
  * PickTargetGroup 0x4bdc30: one resize call (0x4bdda7) then five inline bodies (0x4bdeb8, 0x4bdfbf, 0x4be253, 0x4be4fb,
    0x4be573); ours: call at 801, inline at 810/818/861/893/894 = the same.
  * So the 1449/2503-byte diffs of AddEscorts/PickTargetGroup are register ranks, not inlining (sh3.exe AddEscorts: k in ebx
    from the ctor's cached 0, escorts.m_size in edi, group in ebp, merchants.m_size in memory; ours: group ebx,
    merchants.m_size ebp, escorts.m_size edi, k in memory).
  * UpdateAirStrikes 0x4bf4d0: **the original is 3005 bytes (0x4bf4d0-0x4c008c), not 2427**: Ghidra split it at bogus
    starts 0x4bfe4b and 0x4bfeef (mid-instruction / mid-block; the function's early-exit `je 0x4c0085` jumps past them).
    sh3match compares our length anyway, but frame_map/regdiff need a wrapper that drops the two starts from
    `known_function_starts` (scratch build/sw12/hA/fm_nb.py, as item 73's UpdateCareerStatus note); a caller may want them in
    the extra-starts exclusion. Ours was 3066 bytes (61 over), not 639. sh3.exe sites: bases (both loops) push_back inlined
    with resize called (0x4bf669, 0x4bf82a); targets (both loops) **push_back itself out of line** (`call 0x492a00`, arg
    stored to a temp slot just before: 0x4bf72d/0x4bf8fb); cands inlines resize (0x4bfc6e).
* **UpdateAirStrikes (kept): nearestSub's three FLT_MAX stores are a `for (i = 0; i < 3; i++)` loop** (cl unrolls it; sh3.exe
  0x4bf59e.. interleaves the stores with the g_pSim loads). Its completed `for` makes cl inline loop 1's bases.push_back with a
  resize call, as sh3.exe 0x4bf654 (item 12); before: both loop-1 push_backs out of line. Exact instructions 506 -> 560,
  structural 718 -> 732, frame_map 9 -> 40 of 128 accesses at the original offset (full extent). sh3match's positional
  byte diffs rise 2424 -> 2556 (size 3066 -> 3133; the loop-2 targets site is still inlined, see dead ends).
* **ComputeDeckGunAim 0x4c1990 (kept): 195 -> 38 byte diffs, size 687 -> 907 = sh3.exe, exact 191 -> 256 of 265.** The lead
  (what makes sh3.exe's two target copies differ) answered by measurement: the two copies in sh3.exe are byte-identical
  except the callback push, so the difference is in IL that codegen erases. cl 13.10 tail-merges IL-identical tails and
  compares frame slots:
  * case 2 / default: sh3.exe's spilled `e` is at frame 0x10 in case 2 (0x4c1b5d) and at 0x14 in default (0x4c1ccf, shared
    with p); ours had both named `e` blocks packed into 0x10, so cl merged the RandomFloat tails. The default arm without a
    named `e` (`v = (gun->m_fElevFar - gun->m_fElevBase) - RandomFloat(..)`) gives both slots and keeps both tails (FITTED:
    either arm without `e` gives the same code).
  * target copies: a second FITTED helper AimDeckGunAtTarget1 for case 1 whose only difference is a redundant `(float)` on
    `v = (float)(task->m_f3c - ..)` keeps the copies apart (`-(x - m_f3c)` and `GetSpeed * (range * 10)` also unmerge but
    change code). Both helpers: `range = (float)(RandomFloat(..) + 0.7f);` (redundant cast, item 56) puts the range fstp after
    `push 1` as sh3.exe 0x4c1ae6. The macro takes the helper name.
  * Left (6 instructions per copy): sh3.exe 0x4c1a59 loads all three aim-point words before the first store; ours
    interleaves (load/store/lea).
Dead ends (do not repeat):
* UpdateAirStrikes loop-2 targets site (ours inlines push_back, sh3.exe calls 0x492a00), all with nsfor, all unchanged:
  `CUnit* tu = u` temp, push_back((CUnit*)u), targets as TVector<CTypeID*> / <SNetEntity*>; inner, outer, loop-1 or all loops
  as `if (n > 0) { i = 0; do .. while (++i < n); }` (8 combinations); extra `&&` terms or an extra `continue` at either loop;
  no leader test; `inline` / `__forceinline` helpers for the target / base parts (inline: not inlined, 2631-2727 bytes;
  forceinline: no change); a dead `for` before loop 1 (also inlines loop-1 targets: worse). Measured facts: removing
  `else` before the loop-1 targets `if`, or its `&& DistanceToPlayer(u) < 10000.0`, inlines that site; two completed
  `for`s before loop 1 inline it too. Removing loop-1 bases does not free loop-1 targets (not a sequential budget).
* ComputeDeckGunAim p-copy order: struct copies (float/int/char 12-byte structs, by value or through casts), an initializer
  list, memcpy, x/y/z locals (911 bytes), every store order, a by-value Set(v, x, y, z) helper (fld/fstp form, worse),
  `(float)ap[k]`, reading t after the copy, the transform target as an expression: none gives sh3.exe's three loads first.
  Other non-moving IL variants of the copy: int / double literals, commuted products, `0.7f + ..`, `GetSpeed(true)`,
  `== 0` tests, `(float)10.0`, a speed local.
* AddEscorts: one function-level `i` reused by the first loop (`for (i = 0; ..)`, declared at the top or with escorts):
  identical code (cl splits the webs).
* Sensors Detect 0x518700: not attempted beyond measurement (see Sensors TU map).

## 2026-11-11 thirteenth sweep (helper hA13)

Match counts: Logging 33 -> **34/34**, MisUnitsConfig 57/59, MisContacts 69/71, SM_Mission 4/5 (no other MATCH change; sh3recheck
Mission: 0 losses after every kept change; Mission unit tests 0 failures; vftable_check on fresh MisUnitsConfig / SM_Mission /
MisContacts / Logging objects: 0 mismatched slots). Line counts and line endings unchanged; no header changes.
Kept:
* **Logging CLogbook::Load 0x4b7a80 MATCH (373 -> 0).** Three changes: (1) GetListTail 0x4b7950 returns the constant `0` for a null
  list (was `return pp;`, the same value; the out-of-line copy still MATCHes): inlined into Load, sh3.exe gives the null path its own
  push sequence (`xor edi,edi; push edi ..; jmp` to the shared ctor tail, 0x4b7bda), which only the constant gives; (2) `int n = 0;`
  after `CIniFile ini(file, false);` (sh3.exe pushes the ctor's `false` as `push 0` and sets `xor edi,edi` after the call; written
  first, n's zero is shared with the push); (3) `if (!n) return;` after the loop (FITTED: sh3.exe 0x4b7c84 keeps a dead `test
  edi,edi` before ~CIniFile; without a final use of n cl keeps n only in memory, with it n gets edi plus a stack home as in sh3.exe).
* **MisUnitsConfig GetUnitTexture 0x4b9260 (430 -> 300, 891 -> 908 bytes; sh3.exe extent 912).** The SNK block is `if
  (!unit->m_nCommander) { equipment lookup; return } else {..}` (sh3.exe 0x4b942b `jne` to the commander arm; the lookup falls
  through and is the copy the sensor block later jumps into, 0x4b94e7 / 0x4b954b `je/jmp 0x4b942f`). The FLS block's "NULL" arm has its
  own `return g_UnitSkin;` (FITTED: sh3.exe 0x4b9377 `je 0x4b931b`, the arm joins the FLG copy's NULL push). Left: sh3.exe pushes
  (unit, key) once before the sensor/equipment dispatch and keeps the sprintf tail at the FLG copy (ours at FLS); the commander arm of
  the sensor block has a second dispatch copy (0x4b9541).
* **SM_Mission FindContactInSector 0x4c9c60 (379 -> 169).** `if (!g_pContactsMgr) return false; if (!(.. & 1)) return false;` as two
  tests (sh3.exe 0x4c9cc2 returns in place, `pop edi; ret`; the `||` form put that exit at the end of the function); the bearing
  result reuses the parameter `hi` (FITTED: sh3.exe 0x4c9cb2 stores -1.0f into hi's argument slot [esp+0x1c] and keeps enemy in the
  local slot; with a `bearing` local cl gives enemy the dead argument slot). Left: the land loop and the SetFloat tail rotate
  eax/ecx/edx by one step (sh3.exe has both loops register-identical).
* **MisContacts CSubTargeting::Init 0x4b4200: two logic fixes** (434 -> 447 positional, the frame/register difference is unchanged):
  * the view search walks `player->subObjects` (sh3.exe 0x4b4269 `mov eax,[esp+0x1c]` at depth 0x18 = player), not `scene`;
  * the entry loop skips `e->m_pObject != sub` (sh3.exe 0x4b4340 `cmp` with [esp+0x14] = the spilled FindSubObjectByID result, frame
    +4; stored at 0x4b422a), not `player`.

Dead ends (do not repeat):
* PlatformsInfo ctor 0x4b5320 (267): `int c = sum; .. EngAlloc((m_nInfo = c) * 4)` or `int c = ..; m_nInfo = c;` gives sh3.exe's `mov
  [this+8],eax; shl eax,2` (255, 327 bytes) but this stays in ebp (sh3.exe ebx) and i in ebx (sh3.exe ebp); sum order (fwd/rev), per-loop
  `for (int i`, `n++, i++` order, `m_ppInfo[n++]`, `[i++]` (215), `this->`: no register change; volatile dummies of this/n/i/library at
  the end (+1..+4) do not move this; one at the top gives this ebx but swaps n/i. Not a count tie.
* GetUnitTexture: per-arm returns in FLG/FLS in any combination (only the FLS NULL arm's own return moves anything); a void `?:` chain
  for FLG; inline / __forceinline UnitEquip/UnitSensor helpers (pointer or model result); the sensor block as `if (!commander) {..}
  else {..}` with the dispatch per arm (S1, 931 bytes; with an equipment copy per arm 943): the copies are not merged.
* FindContactInSector: enemy as if/else (two or three arms), `&&` with an empty arm, `if (found) {..}` nesting, `found = found + 1`,
  `bearing = b` first, `found == 0`, `return found != 0`, one loop with a `subs == 0 ?` type test (cl does not unswitch: 384 bytes).
* CRadioMessageList::Update 0x4c8e10 (338; frame 0x3c vs 0x40, sh3.exe 769 bytes, ours 778): ShowRadioMessage written again in the
  m_n04 == 1 arm (sh3.exe has a second push sequence there, jumping into the shared `mov ecx,[g_pRadioReports]` tail): 808 bytes, the
  copies are not merged; the hit compare as `m_fRange >= ..` (352). sh3.exe also has late in bl and hit in cl (ours late in memory).
* ReportContacts 0x4c9330 (274): a TU-local inline / __forceinline `LeaderInWindow(this, leader)` (sh3.exe copies the leader
  `mov eax,ebp` before the window loads, like an inline's by-value parameter), with and without the null test inside: no change.
* OnUnitDestroyed 0x4bb740 (10): item 63's identical-arm RegisterKill under `killerUnit == unit`, `cause == tonnage`, `cause ==
  (int)killerUnit` (10-14), `if (cause)` / `cause == 1` (43).
* SetBearing 0x4b6510 (33): `aob = adj + aob`, `aob = aob + adj`, `m_fAoB = adj + aob`, `adj += aob`, an `r` local, double casts on
  either operand (31), `(float)` casts, `adj * 1.0f`. `aob -= -adj` keeps adj on the stack as sh3.exe (2 bytes: fchs/fsubr instead of
  fxch/fadd), i.e. sh3.exe overwrites aob's register and pops adj; no plain form found.
* AddEscorts: frame_map's nEscorts/nMerchants "SPLIT" is crosswise pairing (the two `= 0` stores and loose alignment); sh3.exe's
  deletion loops read nMerchants from 0x14 and nEscorts from 0x10, as ours. No logic difference.

## 2026-11-11 fourteenth sweep (caller + helper hA14)
Logging 34/34 (code unchanged), MisFight 103/110, MissionGenerator 16/21, Sensors 11/12 (no MATCH change; sh3recheck 0 losses).
* **Logging emission order (caller, codegen-recipes item 86):** the log part is now in sh3.exe's order, byte-identical objects:
  GetListTail defined first (line padding above LogStrDup, `__LINE__` 18/84/85 unchanged), CLogText::IsKindOf and the
  noinline ~CLogText in-class (Logging.h, only Logging.cpp includes it), ctor and Clear before Load, KERNEL_DEFER_OPERATORS with
  EngOperators.h after Logging.h (FITTED) so ??_GCLogEntry, ??_GCLogText, ~CLogText head the end phase as at 0x4b7e60-0x4b7eef;
  GetObjectHeading/GetGridName moved to their address positions. One break remains (0x4b7e60): the end-phase ??_G pair means the
  unit helpers 0x4b7ef0-0x4b851f are a second object; G.Mission_Logging needs a split at 0x4b7ef0 (link level, not done).
* **PickTargetGroup 0x4bdc30 (hA14): 2503 -> 2403, 3191 -> 3083 bytes (sh3.exe 3051), exact 659 -> 800:** one `group` result and
  one return (sh3.exe's shared esi tail 0x4be7c6), the traffic check `group = 0` (0x4be7ae to `xor esi,esi`), rndGroups pushed
  before insts (0x4be4d4), the zone test as two `continue`s (0x4be46c), found flags for the small-ship searches, IsActiveAirBase
  with an early return and the date loads first (0x4bdd64). No behaviour change.
* **UpdateAirStrikes 0x4bf4d0 (hA14): 2556 -> 2480, 3133 -> 3114 (3004):** FITTED AirStrikeFoldPin(.., false) (item 80: the
  3-iteration sideShare loop rolled as at 0x4bf9e7), nearestSub's stores written out, a FITTED zero-trip `for` (item 12's
  inline of loop 1's push_back), `TVector<CEarthCoords*> targets` with a CUnit* cast (the push_back temp of 0x4bf721). Exact
  559 -> 548 (frame still off: 0xb0 vs 0xa8), nostack 731 -> 743; the loop-2 targets push_back stays inline (sh3.exe calls it).
  parC4: 3114 -> 3004 (sh3.exe 3005), exact 612/828, frame 0xa8 and this in ebx: no bs/ts locals, InMissionWindow date/time/exitDate
  read first, loop 1 with its increment in the latch (no increment clause, no continue: loop 2's targets.push_back is a call as in
  sh3.exe and the zero-trip pin is gone); left: frame packing and the side-test branch (codegen-recipes item 142).
Dead ends (do not repeat): PickTargetGroup `groups.size() + insts.size()` operand order; AddEscorts `int k` outside the for,
nested leader `if`, `group->m_units[k]` at each use (register ranks: sh3.exe k ebx, escorts.m_size edi, group ebp);
UpdateAirStrikes `odds > RandomDouble()`, a `double roll`, `(double)odds`, `sideShare[base->m_nSide]`, the pin alone, 10-300
dead `if (0)` statements (loop-2 site not a budget effect); Detect: the two products cl reorders (lines 557/595) are
canonicalised, a redundant `(float)` gains +2/+3 only.

## 2026-11-11 fifteenth sweep (hA15)

No source change kept (MissionGenerator.cpp unchanged); measurements for item 88 (specs in E:\SH3uild\hA15\specs).
* **AddEscorts 0x4bcd60** (base exact 365/582, n 147, 1904 bytes). New calibration: removing the m_size reference of the merchants
  deletion **latch** only (`do {..} while (nMerchants < g_rpD)`, entry test kept) gives 448 / 1888 bytes; the entry test only: 426.
  Identical-arm devices around a `r = Random32()` in case 4 of the traffic switch: a memory condition stops the hoist and cl
  merges the arms after allocation (`if (mission) .. else ..` gives 451 / n 96 / 1888 bytes, = the `&Random32` calibration), but
  it leaves the condition's load (`mov eax,[esp+0x44]`) in the code: not neutral, rejected. Register conditions (nEscorts, group,
  date, i) get the leading call hoisted (no effect); a dead leading store (`nMerchants = 0;`, `i = 0;`) does not stop it;
  `(*Random32)()` / `(&Random32)()` spellings are canonicalised; `if (!&Random32)` etc. emit code or fold. Whole deletion loops
  in identical arms are not merged (+112..144 bytes). for(;;)/break, goto, `>`, `!(>=)`, erase in the for-increment, `TVector&`
  alias, `(&merchants)->size()`, `for (int n = size; ..; n = size)`: identical. After the flip, the rest of the gap is the fill
  loops: sh3.exe keeps the deletion-region Random32 (ebp) for the merchants fill loop's first call (0x4bd123 jumps past the
  back-edge reload 0x4bd125), EngAlloc in ebx at the loop head, m_data in edi (reloaded at the latch), the new unit in ebp; the
  escorts fill loop has m_data edi / m_size ebp. A separate priority case.
* **PickTargetGroup 0x4bdc30**: the current base (exact 762/924, n 93) already beats item 88's inner-latch calibration (`g_rpD = 0`
  in loop 2's inner latch is now 758). Best current calibration: hm_b9 `c0L2_dL1` 776. Identical `k++` arms in the inner latch
  (u/date/time/enemy/k/group conditions) and identical push_back arms: identical or worse (pb arms not merged).

## 2026-11-11 Logging split (link agent's task 6)
* Logging.cpp's 21 unit helpers 0x4b7ef0-0x4b851f (SetTdcSpreadAngle..GetUnitPosition) with g_fTdcSpreadAngle (.data 0x53d0c4)
  and g_szGridName (.bss 0x5546d0) are a second object, `UnitUtils.cpp` (name FITTED): Logging's `??_G` pair heads its end
  phase, so every in-place function after it belongs to another object (codegen-recipes item 86). Logging 13/13 and
  UnitUtils 21/21 MATCH, both in address order (Logging's former out-of-order break at 0x4b7e60 is gone). The layout's
  members follow the match reports by address, so UnitUtils is placed between Logging and MisSelection.

## 2026-11-11 pin pass (counter_scope_search.py pinsweep, codegen-recipes item 94)
* Screened with zero-trip pins (top/end/brace x 0..40, 44..120 step 4; several functions per compile), no MATCH: MisFight
  SelectAttackTarget, Turn, Attack, ComputeDeckGunAim (one outcome each), UpdateAirStrikes (only worse); MissionGenerator
  IsNearShallows, AddPlayerSubs (lines mode too: 7 bytes best), AddEscorts, PickTargetGroup (only worse); MisUnitsConfig
  OnUnitDestroyed; MisContacts UpdateContact; Sensors Detect (+1 identical instruction); sh3commands AI_SM_Actions PopOrder (lines).

### tc6 pass (hB), 2026-11-11 (measured, nothing kept)
* CSubTargeting::Init 0x4b4200: loop/declaration scopings, `h`/`obj` assignment forms, compare order: flat (533, 143/200;
  sh3.exe caches __imp_FindByID in ebp). CMisUnitsConfig::UpdateRadioReports 0x4c9550: `leader` vs `group->m_pLeader`
  in the window test and timer (6 forms): identical (CSE'd). CRadioMessageList::Load 0x4c8940: not an item-102 shape
  (sh3.exe spills k/size in the insertion loop and duplicates the fail-path epilogue).

## 2026-11-12 ord11 pass (helper hB): MisNet emission order (applied, 47 -> 18 in place, fullcheck still fails)
* MisNet.cpp 260/260, every COMDAT byte-identical (objcmp 459; HandleMessage only `$L` labels), 1013 lines CRLF, annotation and
  `__LINE__` lines unchanged, no header edited. Generator re/experiments/vftorder/mk_mn.py (from the pre-ord11 text, sha256 3D13C3F6..),
  probe re/experiments/vftorder/mk_mn_probe.py (counts in-range breaks as fullcheck). Devices (FITTED, no code): late inlines MN_L1..3
  (declared line 8, defined after HandleMessage's brace, line 1013); TMisNetMsg<ID>::GetObjectType specialisations declared on line 40
  (must precede first use: C2908) and defined on lines 355 (0x71-0x75) and 369 (the rest) with dead qualified calls in Serialize 0x6f
  (line 373); item 107 creator specialisations (line 45) + dead references in GetInterface (290); the creators' operator delete
  specialised with MN_L2 (286); MN_L1 in GetInterface/ConfigObject and Serialize 0x6f/0x70/0x72, CCreateAirStrikeMsg::Init, the
  OnReceive/OnSend of MissLogicSaveMsg, the other OnReceive and OnUnitSpawned; MN_L2 in CRemove3DInstMsg Init/Serialize, the other
  Serialize and HandleMessage; MN_L3 in InstantSave; a dead `*(CEarthCoords*)0 = *(CEarthCoords*)0;` (line 420) for the implicit operator=.
  Left in range (11): the 7 TMisNetMsg thunks (one heap-ordered batch, path-dependent), GetInterface 0x4c4c00, GetPhysicalDest 0x4c5d00
  (sh3match binds the folded GetRole to the 0x6f copy), the CUpdateLogicMsg ctor 0x4c6680 (the four in-class default ctors compile
  standalone and pull their `??_G`/thunks), the 15 creator `??_G` 0x4c51f0 (one block at the end; sh3.exe between the TMisNetMsg `??_G` and
  the thunks); 7 more report entries are the CUpdateLogicMsg copies in MisUnitsConfig's range (fullcheck skips them). Rejected: an inline
  specialisation with a late call referenced only by its vftable is never compiled (undefined external); specialising ~TMisNetMsg merges
  the TMisNetMsg/TNetMessage thunks into one batch; specialising the creator ctor emits the creator vftables early (item 106).
  sh3recheck 0 losses; src/tests/Mission pass.

## 2026-11-12 ord12 pass (helper hM): MisNet emission order (applied, 18 -> 17 report breaks, fullcheck range 13 -> 11; still fails)
* MisNet.cpp 260/260, 1013 lines CRLF, no header edited. Lines 398/405/412/419 `MN_L1()` and 801 `MN_L2()` in the ICF-twin Serialize
  bodies that sh3match binds (0x4c4d90 fixed); lines 126-140: the 15 TMisNetMsg thunk annotations permuted to the in-place emission order
  (7c,70,76,78,7d,77,73,7a,75,7b,79,6f,71,72,74; each names its jmp target; sh3.exe by id 77,71,70,7c,72,7b,78,7d,76,79,75,74,7a,73).
  FRAGILE: that order is pointer-ordered and moved with the NetStream.h opt-in of this pass; re-read it in place after any edit
  (re/experiments/vftorder/mn2_scan.py, mn2_inplace.py --list) and regenerate (mn2_gen.py `twins,thunkann=<order>`).
* Left in range: the thunk batch (pads before the includes give a random order per count, best 4 breaks in 60), the creators' `??_G`
  block (needs a MisNet.h opt-in: TMisNetMsg's operator delete cannot be specialised, C2908), the CUpdateLogicMsg ctor (MisNet.h's in-class
  default ctors), GetInterface, GetPhysicalDest (sh3match binds the first TNetMessage GetRole twin). codegen-recipes item 110.

### pb23 pass, 2026-11-12 (caller; MisFight, MissionGenerator measured)
* MisFight CreateAirStrike 0x4bee70 closer (raw 123 -> 115, frame 81 -> 89 of 89 accesses at sh3.exe's slots): the second random pair
  reuses r/a (`r = RandomUnit(10000.0); a = ..;`), found by re/experiments/tieclass/reusescan.py (codegen-recipes item 114). Same
  behaviour (r/a dead after the first pair). Left: the x87 stack of `k = 1 / sqrt(..)` (sh3.exe keeps offX/offZ/dy copies, stores offZ
  early); inline helpers, types, sum orders: identical. EvaluateTarget from/to/full declaration orders: identical.
* MissionGenerator IsNearShallows 0x4bcbb0: scopes/declaration orders of c, offX/offZ, baseX/baseZ never move the frame;
  `c.m_dX = ..` gives the frame but loses the hoist of `i + baseZ` (item 65); `double zi = i + c.m_dZ` 436 bytes. Open.

### pb24 pass, 2026-11-12 (caller; MisEvTrigObj, MissionGenerator; MisFight measured)
* **MisEvTrigObj CTDC::SetBearing 0x4b6510 MATCH** (136; MisEvTrigObj 71 -> 72/72, all MATCH): the AoB adjusted in place as in its
  sibling ApplyObservation 0x4b6c50 (`m_fAoB = v - m_fBearing + m_fAoB; .. m_fAoB += adj; m_fBearing = v;`) instead of an `aob` local and
  `m_fBearing = v` before the add: sh3.exe's `fxch st(1)` before the final `fadd st(1)`. Same behaviour (two distinct members, nothing
  reads them in between). Found by re/experiments/tieclass/opswap.py (first difference at an `a += b` statement); definition/declaration
  orders, ternaries, a result local, `adj + aob`: all identical. Line count kept (two comment lines). The TU is now all-MATCH but its
  emission order has 9 report breaks (many deferred functions; next lever for fullcheck).
* **MissionGenerator IsNearShallows 0x4bcbb0 MATCH** (426; MissionGenerator 17 -> 18/21): sh3.exe's baseX/baseZ slots are c+8 and
  c+0x10, c's own m_dX/m_dZ: `c.m_dX = (lonSq * 600 + subX) * 200; c.m_dZ = ..;` and the loop reads c's fields. cl hoists `i + c.m_dZ`
  out of the inner loop only when c does not escape, i.e. when c2 knows CEarthCoords::NormalizeCoords: the TU now defines it `inline`
  (MapTools.cpp's 0x4ab1e0 body, one line in place of the separator line; compiled out of line, the call stays) - sh3.exe's TU saw
  that inline. With it, **PlaceNear 0x4bc9f0's FITTED `double* d = &unit->m_dX` pointer form was retired** (plain `unit->m_dX = p.m_dX;`
  still MATCH). No other MissionGenerator function changed (sh3recheck 0 losses, emission report unchanged). The same inline in
  MisFight makes CreateAirStrike 1 byte worse (raw 115 -> 116): MisFight did not see it.
* Measured, open: CreateAirStrike's 1/sqrt block (sh3.exe: `fld st(0)` copy of offX, fmul st(1) keeping dy, `fst` offZ, the sqrt
  stored with `fstp st(3)` into the copy's slot: one product is offX * copy; inline InvLen/Len helpers (float/double y), an `x = offX`
  copy, `k = offX` then reassigned: all 116), SelectAttackTarget 0x4c4490 (vptr/m_fY of the inlined copy sink past the pushes in
  sh3.exe). Linkage scan (linkscan.py): no static or external object of a Mission DIFF shows a linkage difference.

### pb25 pass, 2026-11-12 (caller; MisEvTrigObj emission order)
* **MisEvTrigObj in sh3.exe's order (report breaks 9 -> 0; 72/72 MATCH, every function byte-identical).** sh3.exe's order is not
  its source order: the EngAlloc `__LINE__` pushes are 0x3a (58) in CheckZoneObjective 0x4b5970 and 0x7c (124) in CheckZoneTrigger
  0x4b54d0, i.e. the original source had them in our order and cl emitted 0x4b54d0 first. Devices (FITTED, no code; items 104/108):
  each function's sweep is assigned along the address order, a new sweep whenever the source line goes down (greedy, 8 sweeps:
  CheckZoneTrigger in place; CheckNameTrigger..UpdateTonnageObjective 1; UpdateNamedObjective 2; CheckZoneObjective..
  UpdateTonnageTrigger 3; DoUnitEntryEvent..GetNextTube 4; CountSelected..SetBearing 5; SetRange..FindSpeedIndex 6; IsWireGuided..
  the ctor 7), written as ` MT_Lk();` after each function's opening brace (k-level chain `MT_L7() { MT_L6(); } .. MT_L1() {}`
  prepended to the last line, declarations on the first `//` pad line 7). Line count, annotation lines and the `__LINE__` lines 58/124
  unchanged (73 lines edited by re/experiments/vftorder/mt_gen.py). The greedy ladder gave 0 breaks at the first probe; the naturally
  deferred functions (callers waiting for TVector members, inlines) fall into their sweeps without extra calls.
* MissionGenerator GetMapSquare 0x4bc480 is now `inline` (FITTED; TerUtils.cpp has the same inline definition for GetHeight's frame,
  game/TU_MAP.md pb25): no code or order change (21/21 bound, report breaks unchanged), sh3recheck 0 losses.
### pb26 pass, 2026-11-12 (caller; Mission TU splits from plain-.rdata runs)
* **Rule (probe, cl 13.10.3077 /O2):** every namespace-scope `const float` (static, extern or plain, used or not) of an object
  goes into ONE plain (non-COMDAT) `.rdata` section, in definition order, ahead of the object's COMDATs (`__real@` literals,
  `/GF` strings, vftables; function-local `static const` arrays are COMDATs too).  The linker keeps an object's sections
  together in link order, and a COMDAT literal lives in the first object that defines it.  So an unreferenced plain constant
  that follows another object's COMDATs inside one TU's `.rdata` range starts a new object.  sh3.exe has 17 copies of
  -1000.0f; only 0x52d770 is referenced (the `__real@c47a0000` COMDAT), the other 16 are plain header consts.
* **MisEvTrigObj -> MisEvTrigObj.cpp 0x4b54d0-0x4b604f (19/19) + MisTDC.cpp 0x4b6050-0x4b793f (53/53).** Plain -1000.0f 0x529e68
  heads MisEvTrigObj's .rdata (then its __FILE__, 86400.0f, 91.0f COMDATs); a second plain run 500, 3, 30, -1000, 10
  (s_fWideGyroMargin), 300, 1000, -15, 15, 45, 100 at 0x529e8c-0x529eb7 follows them; every .rdata reference from 0x4b54d0-
  0x4b604f lies below 0x529e88, every one from 0x4b6050 on at or above it; no call crosses the boundary (knowscan).  The CTDC
  lines in MisEvTrigObj.cpp are `//` pads (`__LINE__` users 58/124, line count 1123 kept); MisTDC.cpp carries the pb25
  ladder calls (both objects 0 order breaks: still needed, 10 / 25 breaks without them).  Both fully MATCH and in order.
* **MisContacts -> MisContacts.cpp 0x4b26b0-0x4b3f7f (48/48, fully MATCH) + MisTargeting.cpp 0x4b3f80-0x4b51ff (22/23).**
  Plain -1000.0f 0x529c78 heads MisContacts; plain -1000.0f 0x529e40 follows its last COMDATs (__FILE__ 0x529e24, 100000.0
  0x529e38) and precedes FLT_MAX 0x529e44, read only by RayBoxDistance 0x4b3fe0.  Start at PointInBox 0x4b3f80 by grouping (its
  only caller is RayBoxDistance).  g_pSubWeapon / g_bRealismRecognition (0x5546c4/0x5546c8, right after MisContacts' .bss
  0x554694-0x5546c3) defined in MisTargeting.  MisContacts' order: 7 report entries (a greedy ladder alone gives 23 of 33
  breaks: ??_GCContactsManager, the ??_E thunks and the TObjectCreator template members need items 106-110's devices; open).
* **MisFight -> MisFight.cpp 0x4bed20-0x4c008f (5/7) + ContactSettings.cpp 0x4c0090-0x4c03ef (5/5, fully MATCH, in order) +
  CrewAI.cpp 0x4c03f0-0x4c48cf (94/98).** No plain item at the air-strike head (0x52a700-0x52a757 are its COMDATs and
  __FILE__); plain -1000.0f 0x52a758 before the Contacts.cfg strings (read only by CContactSettings::Load); plain -1000, 3,
  30, -1000 at 0x52a948-0x52a957 before the crew-task vftables 0x52a958.  The ContactSettings/CrewAI code boundary inside
  0x4c0090-0x4c125f is FITTED: CWeaponStations and the angle helpers have no own .rdata and score identically in either object;
  kept with the crew AI (it calls AngleDifference / MaxOf).  CCrewAIConfig's statics (.data 0x53d0cc-) are CrewAI's.
* The object after CrewAI (MisNet) starts its .rdata with plain -1000.0f 0x52ab7c (the creator names 0x52ab80+ follow), not at
  0x52aca8 as its row says (not changed: link-level).  CampaignRadioMessages' tail 0x4c8e10-0x4c993f stays: its COMDAT 100.0
  0x52c598 lies before the two plain -1000.0f at 0x52c5a0/4 (they precede MisConsole's vftables).
* Every split: whole-line moves (re/experiments/tieclass/anncheck.py: 72 / 71 / 110 annotations bound as before), each moved
  function byte-identical with the one-object compile (COMDAT string and `$L` label names aside), no symbol defined twice
  (non-ANY COMDAT or plain), sh3recheck 0 losses.  No code change.

### pb27 pass, 2026-11-12 (caller; plain-.rdata scan over all of sh3.exe, MisContacts / MisUnits order)
* plainscan over the whole image (every unreferenced repeated or single const, nice floats, same-TU neighbours): one new
  hidden object, **MisUnitsConfig -> MisUnitsConfig.cpp 0x4b8d60-0x4b9a4f (7/8) + MisUnits.cpp 0x4b9a50-0x4bc2df (51/51, name
  FITTED)**: plain -1000.0f 0x52a034 heads MisUnitsConfig's .rdata (its __FILE__ 0x52a038, GetUnitTexture's strings to 0x52a0c4),
  plain -1000.0f 0x52a0c8 heads the second object (".trace", the CUpdateLogicMsg/TMisNetMsg<0x6f> vftables 0x52a0d8..,
  CMisNetObject 0x52a158, CMisUnitsConfig 0x52a278/284, Init's strings, 36000.0/34000.0 0x52a330); knowscan: ReleaseDistantUnits /
  UpdateUnits know DistanceToPlayer 0x4b9c20; start at OnEngineUnitRemoved 0x4b9a50 by caller grouping; .bss g_UnitSkin |
  g_pSim, g_StartDate.  MisUnitsConfig.cpp keeps every line (`__LINE__` at 52; moved lines are `//`), MisUnits.cpp got the rest
  (splittu3 drop), then its definitions in address order and the MU_L1..3 ladder: report breaks 9 -> 0; fullcheck still breaks on
  `??_E TMisNetMsg<0x6f>` 0x4b9f50 (ours right behind its `??_G` 0x4b9e40; sh3.exe after `??_GCMisNetObject`).
* Other -1000.0f copies are heads of existing objects (MisSelection 0x529fb8, MisNet 0x52ab7c, SM_Mission 0x52c6c4, gameinfo
  0x52dea4, Sensors 0x532ec0: rows start 4 bytes late, link-level, not changed); CampaignRadioMessages' tail stays (100.0 0x52c598
  is read only by its tail and precedes the plain pair).
* **MisContacts 48/48 -> 49/49, order 7 -> 0, simulated layout = sh3.exe's**: GetCreator/GetName specialised (declared line 212,
  defined after their annotations, dead reference in Init), GetPlayerContactPlatform above ~CContactsManager, KERNEL_DEFER_OPERATORS
  with `??3` on MC_L2, TObjectCreator<sUnitContact>'s operator delete and CreateObject (MC_L3) specialised, MisContacts.h opt-ins
  MISCONTACTS_ORDER (sUnitContact operator delete on MC_L4) / MISCONTACTS_OOL (GetObjectType out of class at 0x4b2c70), late depths
  1-6 (codegen-recipes item 118); **CContactsManager::RemoveContact 0x4b3120 reconstructed (MATCH)**, declared in MisContacts.h
  (void*, as MisUnitsConfig.h's view); LookupContact/InfoName `inline` without `static` (FITTED, item 95).  Line count 1440 and
  `__LINE__` lines 312/415 kept (15 `//` pads dropped at the end for RemoveContact's lines).

### pb28 pass, 2026-11-12 (caller; layout walk over every TU, MisTargeting / MisUnitsConfig order, late-push probes)
* **gapwalk.py** (re/experiments/tieclass, codegen-recipes item 119) over all sh3.exe TU-map rows: no code inside any row that
  no annotation covers, except the shared empty `ret` 0x4c4d80 (ICF representative, MisNet's range, deliberately unannotated);
  `--ignore 4b3120` re-finds pb27's RemoveContact.  Between rows: import-thunk runs, the CRT and row ends one byte into the next
  function (link-level, not changed).  No new function.
* **MisTargeting 22/23, order 4 -> 0**: definitions in sh3.exe's address order (whole-block moves; no `__LINE__` user; the picking
  structs travel with FindContactInView), InfoName `inline` (was `static inline`, item 95).  861 lines kept, anncheck 0, every
  function byte-identical.
* **MisUnitsConfig 7/8, order 2 -> 0 (natural forms, no device)**: GetPlayerSettings declared in MisUnitsConfig.h (the in-class
  body removed: only this TU uses it) and defined as a plain member after GetPlayerSlot (sh3.exe 0x4b8da0 between 0x4b8d90 and
  0x4b8de0), on the three blank lines after the banner; RegisterNationNames reads `nation->m_lists[k][j]` (TVector::operator[], as
  the TU's other TVector reads), so it is end-phase behind RegisterUsedNames.  1308 lines and `__LINE__` 52 kept; header 509 -> 504
  lines (no `__LINE__` user); full sh3recheck 151 TUs 0 losses.
* MisUnits' `??_E TMisNetMsg<0x6f>` 0x4b9f50: still open (fullcheck's only MisUnits break).  The thunk follows the first compiled
  user of the TMisNetMsg<0x6f> vftable (probes in item 119); a user-declared CMisNetObject ctor on MU_L1 after ~CMisNetObject gives
  sh3.exe's .rdata order but not the thunk.  Not applied.
* pb34 (type helpers, codegen-recipes item 125): SimExternalData.h's unit-type helpers are declarations for sh3.exe (PageMuseum defines them out of line). MisEvTrigObj's tonnage filters call `IsSubmarineClass/IsWarshipClass/IsMerchantClass` (MisEvTrigObj.h, if-form inlines) and MisContacts UpdateContact `IsWarshipType/IsMerchantType` (MisContacts.cpp lines 300-302): byte-identical to Museum's copies, folded by /OPT:ICF; c2 needs the bodies (m_nArg2 kept in ebx across the calls). 19/19 and 49/49 kept. MisUnits' `??_E TMisNetMsg<0x6f>` 0x4b9f50: still open (late-call / specialisation / dead-reference grids, item 125).
