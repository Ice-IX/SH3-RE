# Piece C (sh3.exe 0x518100-0x519ff2): the Sensors library

Static library linked after ATL in round 2 (re/archive/docs/sh3exe-link.md). It is referenced only by
piece A, at 0x4db5c6, which calls the controller's constructor. Its own references pull the
four round-2 SimData thunks at 0x519ff2-0x51a004; the code itself calls only
CUnit::IsGroupCmdr (0x51a004).

It is SH3 game code, not a third-party library. It calls into the Mission project:
SecondsBetween (0x4b83b0), CContactsManager::FindContact (0x4b2a40) and UpdateContact
(0x4b3710), plus Logging/MisSelection helpers (0x4b7f40, 0x4b7fb0) and g_pSim (0x554a88).

It has no __FILE__ strings, so the directory name `Sensors` is an assumption.

| TU | code | rdata | data/bss | evidence |
|----|------|-------|----------|----------|
| `Sensors.cpp` | 0x518100-0x519c5f | 0x532ec8-0x532f17 (vtable 0x532ec8, floats -14.0f / 15000.0) | .data 0x5439d4-0x5439db (g_fSensorMoon 10000.0f, g_fSensorWaves 1.0f); .bss commons 0x631110/0x631114 (light, dt) | class 0x3b180ecd: sRenderController with 10 sAutoPointer sensor slots, vtable slot 14 BeforeRender, slot 9 Action |
| `SensorParams.cpp` | 0x519c60-0x519ff1 | 0x532f18-0x533043 ("%s range factor" ... "Data/Cfg/Sensors.cfg") | .data 0x5439e0-0x543aff (6 x 0x30 default table) | its .data starts on a new 16-byte boundary after Sensors.cpp's two floats, so it is a separate object; it only reads/writes the table |

Notes
* 0x519d00 (`CSensorsConfig::CSensorsConfig`) has no caller in the image: no code or data
  references it, and there is no dynamic initializer. It survives because the library was
  linked without discarding unreferenced functions.
* The .bss values 0x5fd870/0x5fd878/0x5fd900/0x5fd904 (per-sensor range caps) are defined
  elsewhere (gameinfo code at 0x4fc3b7 writes them).
* The commons at 0x631110/0x631114 (`g_fSensorLight`, `g_fSensorDt`) are defined in `SensorsGlobals.c` (name assumed): only a C object emits uninitialised globals as COMDEF commons, and only piece C references them (0x518df8-0x519b43).
* Observed behaviour: Action's initialisation always leaves `m_bNoSensors` false; that is the
  only source shape that matches. So the "omniscient" path (0x519820) is effectively unused.

0x518700 `CSensorsCtl::Detect` (the per-target detection model) is written as a STUB. Its logic
is complete and the compiled size is 4,150 vs 4,134 bytes. cl allocates registers and stack
slots differently: obj and this land in other registers, and the frame is 0xb4 vs 0xbc.
The model works per sensor:
* gates: sensor class vs target class, emitting radar for RWR, max range, sweep arc,
  aspect/bearing arcs, visible height window;
* a base sweep probability, adjusted by the decay/tracking modifier for known contacts;
* multiplicative fog/light, visibility, waves, range, aspect, own-speed, enemy-speed, noise,
  sensor-height and crew-efficiency factors from SSensorParams;
* a random roll against prob*dt.
It then computes the target's angular extent, checks occlusion by nearer units and a terrain
line-of-sight ray, and reports the contact (and the group's, for a group leader) through
CContactsManager::UpdateContact.

## Behaviour fixes (wrong constants corrected, 2026-11-04)

* Sensors CSensorsCtl::Detect 0x518700 (STUB): the two atan-based rad->deg factors (angular half
  extent of the target and of an occluding unit) were 57.29578f, a value that occurs nowhere in
  sh3.exe; the original loads 57.295784f (0x528f34 = 42652ee2) besides the 57.295776f (0x5264f8) of
  the atan2 bearings.  Found by re/archive/tools/literal_scan.py.

## 2026-11-10 eighth sweep (helper hB8)

Detect 0x518700 re-read block by block against sh3.exe; Sensors.cpp 11/12 (unchanged, Detect STUB).
Logic fixes (evidence = original instruction):
* `range` was the target's speed: `speed = GetSubSpeed(targetSub)` is stored to the slot that the enemy-speed
  factor (`fmul [esp+0x5c]`, 0x51903a) and both UpdateContact calls read (0x5196c4, 0x519708); the prop loop
  starts from propNoise = 0.001 (`fld [esp+0x60]`, 0x51890c), not from the speed. The two UpdateContact calls
  passed `*(float*)&age`; the original passes this speed (age's slot is reused for oleft).
* Terrain ray: `Intersect(from, len, &ray)` with a float length by value (0x51963a), and the ray is Kernel's
  sRayTracingParams (0x28 bytes, as in MisFight.cpp): filter +0 unset, org +4, dir +0x10, tmin = 0 (+0x1c), tmax =
  len (+0x20). Frame 0xb4 -> 0xbc (the original's).
* The two atan2 bearings (target and occluder) use this->m_pUnit (+0x258, 0x5191c8/0x5193f0), not m_pSub->m_pUnit.
* `while (left > 360.0f)` / `right` (`fcom 360 / test ah,41h / jne` exit, 0x519218/0x519269), was `>=`.
* NaN-exact compare forms (item 51/58/59 reading): every `if (!(prob > 0.0f)) continue;` is `prob <= 0.0f`
  (`test ah,41h / jnp`, 10 sites), `visible <= 0.001f`, `proj <= 1.0f || proj >= dist`, `m_fMaxRange[i] >= 0.6f`
  (`test ah,1 / je`, 0x518a8a), `subNoise = SENSORS_MAX(0.001f, noise)` (`fld 0.001 / fcomp noise / jne`),
  smoke `if (targetTop <= min) { w = 0.1f; top = smoke + targetTop; } else top = smoke * 0.2f + targetTop;`
  (`test ah,41h / jp` to the 0.2 arm), bestHeight `!(bestHeight > h)` (`je` skip, 0x51917a).
Shape only: aspect/bearing arc loops `goto aspectOk; } continue; aspectOk:` (no re-test of k after the loop,
original size 4134 with it alone), `chance >= RandomFloat(..)` (chance computed before the call, `fcomp [chance]`),
`tTop < oTop` (operand order), the contact block's `goto lit` dropped (code-identical).
Result: 3398 -> 3299 byte diffs, 107 -> 99 reloc errors, regdiff --nostack 86.1% -> 89.9%; fcmp/test-ah multisets
now identical to the original (sh3_audit). Size 4150 -> 4181 (original 4134).
Left (register allocation, not solved): ours caches 0 in ebx (`xor ebx,ebx` for the n/age/contact tests), this in
esi/obj in ebx where the original has this in ebp (spilled to +0x20) and obj in ebx; the f > 1 / prob = 1 contact
arm is placed out of line (+32 bytes; `goto lit`, `!(f > 1)`, SENSORS_MAX forms are code-identical); frame slot order
of the 0.001 locals. Dead ends: `float* sp = m_pSub->m_pos` for the dir subtraction (+2 aligned only).

## 2026-11-11 twelfth sweep (helper hA12): Detect measured only

CSensorsCtl::Detect 0x518700: original 4134 bytes (Ghidra body 0x518700-0x519725 in four ranges), ours 4181; structural
alignment 1042 of 1159 instructions, frame_map 52 of 209 accesses at the original offset (post-prologue depth 0xcc both).
SPLIT homes: `this` (0x20 / 0xd8 / 0x1c), from/ray/r of the 680-697 block, and split? on visible, w, right, smoke,
targetTop, speed, dir, obj, now: the frame needs item 64/67 work (per-block declarations) before code-level levers. No
source change.
