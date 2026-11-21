# The other game DLLs and plugins: status for a functional from-source build

State of 2026-11-20 (assessment only). Goal as for Kernel ([KERNEL_ASSESSMENT.md](KERNEL_ASSESSMENT.md)):
each image built from source alone, functionally identical (exports, behaviour, data formats, interfaces),
not necessarily byte-identical.

## How to read the table

* **functions / MATCH / DIFF**: the sh3match (ltcgmatch for SH3Sim) reports in `re/progress/<image>/`,
  counted **once per address**. Reports whose source file no longer exists are left out. This corrects
  `progress.py`, which counts every report file: StateMachine has a stale copy `_v_u2.json` of its one TU
  (148 annotated in PROJECT_STATUS, really 74, all MATCH); FileManager a stale `IniFile_hi.json`
  (263 -> 232, 9 DIFF -> 2); MessageNet's 124 annotations sit at 111 addresses (ICF folds, not an error);
  Kernel see KERNEL_ASSESSMENT.md. *Fixed 2026-11-20 (K0): the stale reports are deleted and `progress.py`
  skips reports of missing TUs and plain reports of TUs that have an `.ltcg.json`; it now gives these
  figures (MessageNet's ICF aliases aside).*
* **STUB**: annotations still marked STUB in the source.
* **unannotated**: code in the image's own range that no annotation covers (rough scan: Ghidra starts +
  report addresses, padding excluded). Mostly compiler-emitted code (STL instantiations, implicit
  members) or third-party libraries; named where known.
* **pure-source link**: a layout that links compiled source only. "yes" = the image's main layout has no
  blob (`re/layouts/<image>.py`); "_src" = a separate `<image>_src.py` exists next to a hybrid relink; the
  number is its last recorded differing-byte count (positional, not a quality measure).
* **GWX patched**: GWX ships a patched copy of the image (H.sie / Stiebler). A rebuilt vanilla image
  replaces those DLL-side features, so with GWX it must come together with the native features
  (`docs/community-patches/PLAN.md`, "Temporary GWX-DLL compatibility and the native-DLL plan").

## Status

| image | functions | MATCH | DIFF (n / bytes) | STUB | unannotated | pure-source link | GWX patched | notes |
|---|---|---|---|---|---|---|---|---|
| Kernel.dll | 569 | 496 | 73 / 50,609 | 0 | 15 small (compiler-emitted) | yes: `build_kernel.py` + `check_dll.py` pass (K0) | no | /LTCG; static D3DX 9.0a; see KERNEL_ASSESSMENT.md |
| DrawLib.dll | 81 | 81 | 0 | 0 | ~0.1 KB | yes, byte-identical | no | done |
| property.dll | 86 | 86 | 0 | 0 | 0 | yes, 1 byte (.reloc VirtualSize) | no | done |
| StateMachine.dll | 74 | 74 | 0 | 0 | ~7 KB STL, static CRT (/MT) | yes, 421 (ICF survivors) | no | done functionally |
| MissionEngine.dll | 21 | 20 | 1 / 309 | 0 | 0 | yes, 137 | no | |
| movietex.act | 31 | 30 | 1 / 3,196 | 0 | ~1 KB | yes, 50 | no | Bink import |
| BezierWaypoint.act | 50 | 48 | 2 / 352 | 0 | ~0.7 KB | yes, 857 | no | |
| anim.act | 68 | 66 | 2 / 1,783 | 0 | 0 | yes, 3,220 | no | |
| FileManager.dll | 232 | 230 | 2 / 1,459 | 0 | ~1.3 KB | yes, 595 | yes ("KC" user folder) | native plan: SetUserPath, CIniFile::NewSection (MATCH) |
| MessageNet.dll | 111 | 109 | 2 / 1,418 | 0 | ~10 KB STL map/list instantiations | yes, 7,463 (function order) | no | `TIDManager::Reset` (not annotated) also differs |
| LipsSync.act | 132 | 129 | 3 / 1,083 | 0 | 0.1 KB | yes, 10,665 | no | |
| EventCamera.act | 88 | 84 | 4 / 3,657 | 0 | ~0.9 KB | yes, 11,495 | no | |
| CameraManager.act | 62 | 55 | 7 / 213 | 0 | 0 | yes, 4,513 | no | |
| CameraBehavior.act | 380 | 373 | 7 / 2,826 | 0 | ~1 KB | _src 58,916 (hybrid 0) | yes (H.sie) | periscope vibration moves to the exe |
| StateMachineCtl.act | 159 | 151 | 8 / 1,048 | 0 | 0.1 KB | yes, 23,644 | no | |
| Particles.act | 48 | 40 | 8 / 16,418 | 0 | ~1.4 KB | yes, 41,966 | no | large DIFFs (FastParticleGenerator) |
| SH3Sound.act | 192 | 182 | 10 / 10,287 | 0 | ~1.3 KB | yes, 45,873 | yes (Stiebler 4C) | native plan: SdSpeechCtl::Speak (MATCH) |
| Utils.dll | 201 | 186 | 15 / 7,423 | 0 | 0.2 KB | yes, 7,338 | no | |
| Multiplayer.act | 1,134 | 1,119 | 15 / 4,543 | 19 | ~177 KB, mostly the ubi.com SDK | _src 185,216 (SDK as a blob of original bytes, `ret` placeholders for unwritten SDK functions) | no | third-party SDK: Q10 |
| EffectManagers.act | 105 | 88 | 17 / 2,827 | 0 | ~4.7 KB (to check) | yes, 14,772 | no | |
| SimData.dll | 747 | 727 | 20 / 9,355 | 1 | 0.5 KB | yes, 86,990 | no | sh3.exe imports 68, MissionEngine 17 |
| SH3Controllers.act | 573 | 533 | 40 / 25,011 | 1 | ~2.2 KB | _src 112,697 (hybrid 813) | no | |
| Sound.act | 229 | 188 | 41 / 12,856 | 3 | ~84 KB VC6 Ogg Vorbis / EAX | _src 145,205 (Vorbis/EAX/libogg as blobs of original bytes) | no | third-party libraries: Q10 |
| EnvSim.act | 318 | 264 | 54 / 39,710 | 0 | ~1.6 KB | _src 105,870 (hybrid 563) | yes (H.sie, Stiebler) | native plan: SEnvMgr::Animate (DIFF) |
| SH3Collisions.act | 543 | 424 | 119 / 55,415 | 0 | ~1.5 KB | _src 135,920 (hybrid 674) | yes (H.sie) | native plan: HitDamage (DIFF) or GetDamage (MATCH) |
| SH3Sim.act | 978 | 715 | 262 / 132,947 + 1 MISSING | 1 | ~4.7 KB | _src 176,263 (hybrid 2,433); the layout's placeholder table for unwritten names is empty | yes (H.sie, Stiebler) | /LTCG (38 of 41 objects); native plan: Reload, Detect, vf42 (DIFF), vf41, obj_Sensor copy ctor (MATCH) |
| Intro.dll | - | - | - | - | all (~42 KB .text) | no: only `Intro/Intro.h` (the one export `PlayIntro`) | no | not started; static CRT, uses ole32 (video playback); imported by sh3.exe only |

> **NOTE (SH3Collisions.act; user decision 2026-11-20, QUESTIONS.md Q4).** The from-source Kernel.dll has a
> free layout, so GWX's patched SH3Collisions no longer finds its return-address fingerprint in Kernel's
> `sObject::Action` (0x1000e8a0) and **H.sie's collision-damage fix silently stops working with GWX's
> plugins**. It must be **re-verified once our own SH3Collisions is native** (the native plan moves the fix
> into it; community-patches/PLAN.md).
> **2026-11-21: restored by a TEMPORARY (GWX-DLL compatibility) device** (KERNEL_ASSESSMENT.md section 12).
> build_kernel.py's filler puts sObject::Action at ....e7e0 again. The community-patch exe enters
> SH3ColManager::Action at the original's stack depth. **The clean native fix is still to do:** our own
> SH3Collisions applies `CollisionDamageFactor` in ColisionableObject::HitDamage (type 3, the player's
> ColisionableObject). This needs no stack fingerprint. It also covers what H.sie's test misses: grounding
> (OnImpact) and the zone damage. Then the filler, KEPT_SITES' `jmp back` and CPGwxSceneAction.cpp go.

Not game code, not planned: `sh3.dll` (StarForce), `binkw32.dll` (RAD Bink), `EaxMan.dll` (Creative),
`msvcr71.dll` / `msvcp71.dll` / `dbghelp.dll` (Microsoft), `Sh3MissionEditor.exe` (the editor), `hsie.act`
and GWX's `Terrain.act` (mod files).

## What blocks a functional pure-source build, per group

* **Done or nearly (0-4 DIFF, already link without original bytes):** DrawLib, property, StateMachine,
  MissionEngine, movietex, BezierWaypoint, anim, FileManager, MessageNet, LipsSync, EventCamera. Needed:
  a functional review of the few DIFFs (most are already recorded as register/scheduling only in the
  image docs), a committed build entry point and an interface check (exports, imports, vftables), and a
  load test like Kernel's. Roughly one agent session for the whole group.
* **Small review load (7-20 DIFF):** CameraManager, CameraBehavior, StateMachineCtl, Particles, SH3Sound,
  Utils, EffectManagers, SimData. Same work; Particles' 8 DIFFs are 16 KB of float code and the largest
  item in this group. SimData's one STUB must be finished. EffectManagers' unannotated ~4.7 KB must be
  identified (compiler-emitted or unwritten).
* **Large review load:** SH3Controllers (40 / 25 KB, 1 STUB), EnvSim (54 / 40 KB), SH3Collisions (119 /
  55 KB), SH3Sim (262 / 133 KB, 1 MISSING report entry, 1 STUB, LTCG). For these the from-source layouts
  already link without original bytes; the gap is the DIFF review (or matching) and, for SH3Sim, an LTCG
  build like Kernel's.
* **Third-party code without source for this toolchain:** Sound.act (VC6-built Ogg Vorbis / EAX / libogg,
  ~84 KB) and Multiplayer.act (the ubi.com SDK, ~177 KB). "From source alone" is not possible for these
  parts without a decision (Q10): rebuild the matching public libvorbis/libogg release from source (Sound),
  keep the libraries as binary objects, or drop/stub the feature (Multiplayer's ubi.com online service no longer runs; LAN play may still matter).
* **Not started:** Intro.dll (the whole DLL, ~42 KB of code, one export).

## Proposed order after Kernel

Runtime dependencies do not force an order: every game module imports every other one by name, so a rebuilt
DLL runs next to original ones, and each can be tested alone. The order below follows value (the native-DLL
plan of the community patches, then sh3.exe's own needs) and effort.

1. **Kernel.dll** (this plan). Also unblocks the Modernization MSAA work (`SetAntiAliasing`, A4 in
   `docs/modernization/RESOLUTION_DESIGN.md`).
2. **FileManager.dll and SH3Sound.act** - the two native-plan images marked "links fully from source:
   ready" (2 and 10 DIFF). Their native features (user folder, NewSection fix, smoke/Fido speech) replace
   the temporary GWX-DLL compatibility first.
3. **The "done or nearly" group** in one batch (DrawLib, property, StateMachine, MissionEngine, movietex,
   BezierWaypoint, anim, MessageNet, LipsSync, EventCamera): cheap, and it gives a full set of the small
   modules.
4. **EnvSim.act** (native plan: bad weather, random first weather period, Stiebler's weather in
   SEnvMgr::Animate).
5. **SH3Collisions.act** (native plan: collision damage factor; also removes the only position dependence
   on Kernel, the GWX fingerprint of Kernel's sObject::Action, see KERNEL_ASSESSMENT.md section 3).
6. **SH3Sim.act** (native plan: torpedo reload, wolfpack sensor, battery, ship speed, shallow-water asdic,
   the u_tanker accessor). Largest; reuses Kernel's LTCG build tool (`build_ltcg_dll.py`).
7. The rest: SimData, Utils, CameraBehavior, CameraManager, StateMachineCtl, EffectManagers, Particles,
   SH3Controllers; then Sound and Multiplayer after Q10; Intro.dll last (independent, not started).

Steps 2-3 can run in parallel with the Kernel packages (disjoint projects).
