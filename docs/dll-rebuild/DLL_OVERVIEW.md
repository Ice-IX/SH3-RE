# The other game DLLs and plugins: status for a functional from-source build

State of 2026-11-20 (assessment), updated 2026-11-21 by package s1a (stage 1 phase A: the generic build,
check and emulation tooling; sections "Functional from-source builds", "Phase B work packages" and "x86_64
audit list" below). Goal as for Kernel ([KERNEL_ASSESSMENT.md](KERNEL_ASSESSMENT.md)):
each image built from source alone, functionally identical (exports, behaviour, data formats, interfaces),
not necessarily byte-identical.

**Short version (2026-11-21):** `python re\tools\build_all_dlls.py OUT` builds **24 of the 27 images from
source alone, every one links with 0 unresolved symbols and passes check_dll.py** (exports + ordinals,
imports, exported vftables slot by slot, exported data, sections, base). Not buildable yet: Sound.act
(third-party Vorbis / mpglib / wave-reader code, Q10 b), Multiplayer.act (ubi.com SDK, Q10 c), Intro.dll
(not started). The work left is the review of 665 DIFF functions (FUNC-EQ) and those three images.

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
  blob (`re/archive/layouts/<image>.py`); "_src" = a separate `<image>_src.py` exists next to a hybrid relink; the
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

(The table above is the 2026-11-20 assessment; its "pure-source link" column is the byte-level layouts'
residue. The functional builds are in the next section. Fresh counts by address: `progress.py --all`;
they equal the table except SH3Controllers 575 annotations at 573 addresses and sh3.exe 3,970 at 3,955.)

## Functional from-source builds (s1a, 2026-11-21)

### Tools

* **`re/tools/build_dll.py IMAGE OUT [--jobs N] [--audit] [--no-check] [--original DLL] [--keep-objs]
  [--implib-dir DIR] [--no-gwx-collision]`**: one generic build for every image (`--list` prints the
  recipes). The recipes are data in **`re/tools/dll_recipes.py`**: TUs in link order, /GL TUs (Kernel,
  SH3Sim: compiled as ltcgmatch does, linked /LTCG), precompiled headers (/Yc first, then the /Yu users),
  per-TU defines (SimData's Placeholder.cpp three times), resource scripts (Utils.rc), libraries, extra
  link flags, the module-name .def, the original to check against, and `missing`. They follow the
  from-source layouts (`re/archive/layouts/<image>_src.py`, else `<image>.py`) minus every byte-identity device
  (Q6): no blob, no POST, no hint-patched import library, no import-order / phantom-stub / ballast object,
  no filler, no LateLib. The FITTED `Placeholder*.cpp` TUs stay: they are source (dead code /OPT:REF drops)
  and reproduce the original's import set. Libraries: `dll:X` = the import library of **our** build of X
  (`--implib-dir`, else X is built first into `OUT\deps\<image>`); MSVCP71 from the committed name data
  (`implibdata.py`, the toolkit has no msvcprt.lib); binkw32.lib from RAD's DLL's export names (third party,
  read as data); everything else the toolkit's / SDKs' libraries as shipped. Exit 0 built + check passed,
  1 check failed, 2 compile / link failed, **3 not buildable from source yet**: the recipe's `missing` list
  plus the names a trial link (`/FORCE:UNRESOLVED`, deleted afterwards) leaves undefined.
* **`build_kernel.py`** is now `build_dll.py kernel` (same command line, same library names; build.ps1,
  test_build_kernel and the K* harnesses unchanged). Check: the Kernel build of build_dll.py and build
  `kernel_msaa3` (old build_kernel.py, same sources): `kmsaa/fncmp.py` **672 common functions, 0 differ**;
  check PASS, the GWX collision check PASS (filler 0xd0, sObject::Action at 0x1000e7e0).
* **`re/tools/build_all_dlls.py OUT [--only A,B] [--jobs N]`**: every recipe in dependency order (each
  image links the import libraries of the ones before it), check_dll on each, a table (image, built,
  check, MATCH / FUNC-EQ / DIFF, what blocks it), `OUT\summary.json`. Wired into build.ps1 since 2026-11-25
  (its DLL stage; `-NoDlls` skips it; EOS1_eosC.md).
* **`check_dll.py`**, generic rules added: an unnamed slot target of the original (compiler-generated
  `??_E` vector deleting destructors, which no report binds) is compared **by its code** (same
  instructions; relocated operands / call targets by name where both sides have one); a vftable's slot run
  also ends at the next address a `mov dword ptr [mem], imm32` stores (the next vftable: the original names
  only exported ones); a **phantom import** (an IAT slot no relocated operand refers to) missing or extra is
  reported, not failed; per-image allow-lists `ALLOWED_NEW_EXPORTS` (Kernel MSAA) and
  `ALLOWED_MISSING_IMPORTS` (SH3Collisions: MSVCP71's `basic_string::c_str`, which the original's PCH
  objects call in six STL error paths and our non-PCH compile inlines).
* **Clean-clone fix (2026-11-21).** check_dll named the original's functions from the git-ignored
  re/progress reports, so in a clone (the user's machine) Kernel's check failed: "0 names for the
  original", every `??_E` slot 0 "has no known name", sController / sSphericalLight slot counts wrong
  (the slot run had no name to stop at). Now the check reads **`re/tools/data/dll_check/<image>.json`**
  first (committed, 24 images; written by `dll_check_data.py` from the reports: the names at the
  original's data addresses and at every code address data points to, the exported vftables' slot counts
  and the exported data extents, plus the original's size / SHA-256; names and numbers only). The reports
  are the fallback; with neither the check stops with a clear message. Results with the data alone are
  identical to those with the reports (24 / 24 PASS, the same slot and byte counts). `progress.py` now
  reads `SH3_ROOT\re\progress` (it was a fixed E:\ path), and emucheck falls back to the data too.
* **`emucheck.py`** for any image (`--image`, original from the recipe, `--new` = our build); import pops
  from our builds of the other game DLLs (`--dlls`, default build_all_dlls' OUT) and from the SDK import
  libraries' decorated symbols; the generic harness options of K1-K4 / kmsaa folded in: `--follow SYM`,
  `--set NAME[+OFF]=V`, `--name`, `--pair-statics`, `--mem`, `--reg`, `--ret-of`, `--code`, `--com
  TARGET=IFACE` (fake SDK COM object, methods named `IFACE::Method` with the header's pops, e.g.
  `--com ret:imp:d3d9.dll!Direct3DCreate9=IDirect3D9`, `--com pD3DDevice=IDirect3DDevice9`), `--deref N`.
  The how-to for review packages is in its docstring ("How to use it for a review package"). Smoke runs:
  BezierWP::Load and its constructor (40 / 40 equal, the constructor's 80 Kernel calls stubbed with pops
  from our Kernel.dll), CBigFileManager::OpenBigFile (20 / 20), Kernel's k3emu evidence run 1000a320 (30 /
  30, the k3emu source patch still applies). **First lead for phase B:** FastParticleGenerator::Update
  (Particles 0x10003930, 30 cases `--args p,i:0:20,f:0:1`): 19 cases DIFFERENT, the original reads one byte
  at arg0+0x4 + k*0x190 (a per-particle flag) that ours does not read.
* **`progress.py --all`**: one line per image counted **by address** (several annotations of one address,
  ICF folds, count once); `progress.py IMAGE` adds a "by address" line where they differ. Per-image FUNC-EQ
  files `re/archive/tools/data/func_eq/<image>.json` are read for every image (only kernel.json exists so far);
  `emucheck.py --record --image X` writes X's. Stale reports: none left except the 7 plain Kernel reports of
  /GL TUs, which progress.py already skips (they are sh3match's non-/GL view, not stale TUs; kept).
* Test: `re/tests/test_build_dll.py` (recipes cover every project .cpp, dependency order, the DrawLib build
  with Kernel as a built dependency + check, a swapped vftable slot fails, Sound exits 3 with its list).

### Results (`build_all_dlls.py build\s1a\all`, 2026-11-21; by address)

| image | built | check | functions | MATCH | FUNC-EQ | DIFF left | notes |
|---|---|---|---|---|---|---|---|
| Kernel.dll | yes | PASS | 574 | 503 | 71 | 0 | done (K0-K7, kfinal) |
| DrawLib.dll | yes | PASS | 81 | 81 | 0 | 0 | done |
| property.dll | yes | PASS | 86 | 86 | 0 | 0 | done |
| StateMachine.dll | yes | PASS | 74 | 74 | 0 | 0 | done (one ??_E slot compared by code) |
| MessageNet.dll | yes | PASS | 111 | 109 | 0 | 2 | 8 ??_E slots by code |
| FileManager.dll | yes | PASS | 232 | 230 | 0 | 2 | |
| Utils.dll | yes | PASS | 201 | 186 | 0 | 15 | `/SECTION:.rsrc,R` (the original's .rsrc is read-only) |
| SimData.dll | yes | PASS | 747 | 727 | 0 | 20 | 1 STUB (CSimData ctor); 5 ??_E slots by code |
| MissionEngine.dll | yes | PASS | 21 | 20 | 0 | 1 | |
| movietex.act | yes | PASS | 31 | 30 | 0 | 1 | |
| BezierWaypoint.act | yes | PASS | 50 | 48 | 0 | 2 | |
| anim.act | yes | PASS | 68 | 66 | 0 | 2 | |
| LipsSync.act | yes | PASS | 132 | 129 | 0 | 3 | |
| EventCamera.act | yes | PASS | 88 | 84 | 0 | 4 | |
| CameraManager.act | yes | PASS | 62 | 55 | 0 | 7 | 3 STUB |
| CameraBehavior.act | yes | PASS | 380 | 373 | 0 | 7 | |
| StateMachineCtl.act | yes | PASS | 159 | 151 | 0 | 8 | |
| Particles.act | yes | PASS | 48 | 40 | 0 | 8 | emucheck lead (above) |
| SH3Sound.act | yes | PASS | 192 | 182 | 0 | 10 | |
| EffectManagers.act | yes | PASS | 105 | 88 | 0 | 17 | |
| EnvSim.act | yes | PASS | 318 | 264 | 0 | 54 | |
| SH3Collisions.act | yes | PASS | 543 | 424 | 0 | 119 | c_str allow-list entry |
| SH3Controllers.act | yes | PASS | 573 | 533 | 0 | 40 | 1 STUB |
| SH3Sim.act | yes | PASS | 978 | 715 | 0 | 262 | /LTCG; 1 STUB; the 1 MISSING (SimWriteInt 0x100255b0) is inlined everywhere by LTCG, nothing refers to it |
| Sound.act | no (exit 3) | - | 229 | 188 | 0 | 41 | missing: the wave reader + mpglib, their constant pool, Ogg Vorbis / vorbisfile + EAX glue, libogg; undefined: `_ov_open_callbacks _ov_info _ov_pcm_total _ov_clear _ov_raw_seek _ov_read _WaveOpenFile _WaveStartDataRead _WaveReadFile _WaveCloseReadFile _decode_header mpstr::InitMP3 / ExitMP3 / DecodeMP3` |
| Multiplayer.act | no (exit 3) | - | 1,134 | 1,119 | 0 | 15 | missing: the ubi.com SDK, the unwritten GameService\Source functions, 19 STUB; 39 undefined: CGSLobbyRemote (9) and CGSLobbyLan (11) members, GSConfigOpen / Close / GetInt / GetRouter, the PageMode* / CPageNetSession Update, CPageBase::GetC, 9 destructors (SPlayerId, CSessionDesc, CSession, CPageRecord, SPagePlayer, SPageSession, SGameResult), ClientPlayer::SetName, SByteFifo::GetBuffer |
| Intro.dll | no (exit 3) | - | 0 | 0 | 0 | 0 | the whole DLL |
| **all** | **24 / 27** | **24 PASS** | 11,172 | 10,435 | 71 | 665 | sh3.exe excluded |

Every built image has the original's import set exactly (the Placeholder TUs carry the phantoms), the same
exports with the same ordinals and the same exported vftables / data. The check is the interface; the
behaviour of the 665 DIFF functions is the phase-B review.

(Correction, 2026-11-24: the "all" row above does not add up; the column sums of that table are 7,217 functions,
6,505 MATCH, 71 FUNC-EQ, 640 DIFF.)

### Phase B wave 1 results (`build_all_dlls.py`, 2026-11-24; by address)

P1-P7 are finished (package docs P1.md-P7.md, evidence in `re/archive/experiments/p1` .. `p7col`, FUNC-EQ records in
`re/archive/tools/data/func_eq/<image>.json`). Every image of wave 1 is at **DIFF 0** and passes check_dll; sh3.exe is
still byte-identical (302e838e) and Kernel.dll unchanged (fncmp 0 against the phase-A build).

| image | functions | MATCH | FUNC-EQ | DIFF left | package |
|---|---|---|---|---|---|
| Kernel.dll | 574 | 503 | 71 | 0 | K0-K7 |
| DrawLib, property, StateMachine | 241 | 241 | 0 | 0 | - |
| MessageNet / FileManager / MissionEngine | 111 / 232 / 21 | 109 / 230 / 20 | 2 / 2 / 1 | 0 | P1 |
| movietex / BezierWaypoint / anim | 31 / 50 / 68 | 30 / 48 / 66 | 1 / 2 / 2 | 0 | P1 |
| LipsSync / EventCamera | 132 / 88 | 129 / 84 | 3 / 4 | 0 | P1 |
| CameraManager / CameraBehavior | 62 / 380 | 58 / 373 | 4 / 7 | 0 | P2 |
| StateMachineCtl / SH3Sound | 159 / 192 | 152 / 182 | 7 / 10 | 0 | P2 |
| Utils / EffectManagers / SimData | 201 / 105 / 747 | 186 / 88 / 727 | 15 / 17 / 20 | 0 | P3 |
| Particles / EnvSim | 48 / 318 | 40 / 268 | 8 / 50 | 0 | P4, P4b |
| SH3Controllers | 573 | 536 | 37 | 0 | P5 |
| SH3Collisions | 543 | 432 | 111 | 0 | P6, P7 |
| SH3Sim.act | 978 | 715 | 0 | 262 | wave 2: P8-P10 |
| Sound.act (not buildable) | 229 | 188 | 0 | 41 | wave 2: P11 |
| Multiplayer.act (not buildable) | 1,134 | 1,119 | 0 | 15 | wave 2: P12 |
| Intro.dll (not started) | - | - | - | - | wave 2: P13 |
| **all** | **7,217** | **6,524** | **374** | **318** | 24 / 27 built, 24 PASS |

Wave 1 found and fixed real behaviour differences in our source in every package (one or more per image;
each package doc lists them). Examples: CSaveDamageMessage::Serialize read the zone-state pointer at the wrong
offset (save / network data), EnvSim's sky search picked the neighbouring entry, the sun/moon update missed
the equality case, SH3Controllers' searchlight / watchman / deck-gun message handling, SH3Sound's music-off
on a missing ini, StateMachineCtl's wrong vftable slot, ColisionableObject's network message role and hit
point. Original bugs are reproduced and documented (user decision). Accepted exceptions, each justified in
its package doc and func_eq entry: 1-ulp differences, live at the game's 64-bit precision; accepted (they
show at 53-bit and 64-bit and not at 24-bit; the game runs at 64-bit, not 24-bit: `DoFrame` sets `_PC_64`
every frame, docs/stability/audit3/verification.md section 2) (SH3Collisions Constrain, Push, CTerrainCollider::Collide, SweptSphere, ImpulseBetween,
ImpulseOnSurface, CollidePair, RayCollide; EnvSim RandomWeather; BirdCtrl::UpdateFlock was one until the
end-of-stage-1 coverage round found and fixed its cause, EOS1_eosB.md),
commuting call orders and spill-only differences. Open follow-ups for the global binding check after wave 2:
`IMessageNet.h` declares `IIDManager::vf18()` int where it is `IsServer()` bool (only SEnvMgr::Init calls it
through that view, worked around there); P5's 8 functions whose `--fpx` value multisets differ with all
outputs equal.

### Phase B wave 2 results: every image built from source (`build_all_dlls.py`, 2026-11-25)

P8, P9 / P9b / P9c, P10 (SH3Sim), P11 (Sound), P12 (Multiplayer), P13 (Intro) and callcheck are finished
(docs P8.md-P13.md, CALLCHECK.md; harnesses re/archive/experiments/p8sim, p9, p10sim, p11, p12, p13, callcheck).
**All 27 images build from source alone and pass check_dll, at DIFF 0.** sh3.exe is still byte-identical
(302e838e); Kernel.dll is unchanged since phase A (fncmp 0, rebuilt from both commits' own sources).

| image | functions | MATCH | FUNC-EQ | DIFF left | package |
|---|---|---|---|---|---|
| SH3Sim.act | 999 | 731 | 267 | 0 | P8 (77), P9 / P9b / P9c (83), P10 (108); SimWriteInt by review |
| Sound.act | 264 | 214 | 50 | 0 | P11; at build time libogg 1.0 / libvorbis 1.0 / LAME 3.96.1 excerpts, since 2026-12-17 libogg 1.3.6 / libvorbis 1.3.7 / dr_mp3 (the mpglib port is gone: these counts are P11's) |
| Multiplayer.act | 1,134 | 1,119 | 15 | 0 | P12; ubi.com SDK = graceful stub, LAN kept |
| Intro.dll | 27 | 27 | 0 | 0 | P13 (the DirectX 9 SDK VMR9 Windowless sample, cut down) |
| SH3Collisions.act | 543 | 433 | 110 | 0 | callcheck: ~DamageEffects now MATCH |
| **all 27 images** | **7,300** | **6,594** | **705** | **0** | 27 / 27 built, 27 PASS (SH3Sim's 1 MISSING, SimWriteInt, counted in its 999) |

**Third-party code** (user decisions, QUESTIONS Q10, 2026-11-24 and 2026-12-17): libogg 1.3.6 and libvorbis 1.3.7
(BSD) and dr_mp3 0.7.4 (MIT-0) are NOT in the repository. re/tools/third_party.py verifies the downloaded archives
against re/tools/data/third_party.json (archive and per-file SHA-256) and extracts them (docs/BUILDING.md,
"Third-party source archives"; Sound/THIRD_PARTY.md). Up to 2026-12-17 the build used libogg 1.0 / libvorbis 1.0 (as
1.4b) and seven unchanged excerpts of LAME 3.96.1's mpglib (LGPL) for the rebuilt mpglib port; the user replaced the
port by dr_mp3 and updated the Xiph libraries (src/tests/Sound/run_mp3_compare.py and run_ogg_compare.py compare
the new decoders with 1.4b's). No GPL or LGPL code is used.

**Real behaviour differences fixed in wave 2** (each in its package doc), among them: SH3Sim's acoustic torpedo
had no homing at all (vftable slot 29 missing); the AI escorts called the K-gun with 3 arguments where it takes
4 (garbage throw distance and stack corruption); 8 multiplayer message Serialize bodies were unannotated
placeholders (a different wire format); g_SimDetection's sensitivities were 0 (divide by zero); dive-bomb
release tested the wrong distance; Sound's buffer flags, Stop / Reset and the 3D mode table; Multiplayer's
replay reader / writer swapped (a heap overrun) and the session strings sent as raw bytes; Intro's SBCS string
functions; callcheck's signed date division, water clip texels, ammo-info message handler and a
CDamageMessage leak.

**Lessons that changed the method** (wave2 brief, CALLCHECK.md): sh3match MATCH does not prove call or data
targets (fixed by callcheck / targets.py: every target resolved by code / data bytes, recursively); unannotated
placeholders are invisible to the counts (coverage passes); initialized data must be compared on its own
(datacmp.py); a stub's inferred argument count can hide a wrong call (callargs.py); harness case caps can
subsample silently (now reported); and a FUNC-EQ record needs its branch coverage stated.

**First in-game test (2026-11-26):** a crash on entering the world. cmdr_AIShip::vf38 pushed an argument the
original does not push at a vtable call (the hit manager's slot 17); fixed. A new call-argument audit over
every FUNC-EQ function of every image found no other case (CRASH_2026-11-26.md).

**End of stage 1** (the global check, 2026-11-25). Done: IMessageNet.h's vf18 is `bool` now (EnvSim
unchanged by fncmp, sh3.exe identical); Intro.h's comment; StateMachine's statically linked CRT targets
(callcheck: 648 targets resolved by full walk, 0 FAIL); build.ps1 builds all 27 images with the
third-party setup (EOS1_eosC.md); the call-argument and data audits over every image (EOS1_eosA.md: one
fix, EnvSim DisableTransparentSorting AfterRender); the float-constant audit over all 27 images (7,299
functions, 6,874 constants by bytes: 0 MATCH function flagged, every VALUE / COUNT flag benign) and the
branch-coverage audit of all 705 FUNC-EQ records (original's 8,749 jccs: 6,509 both ways, 1,693 one way,
547 never; every record carries its coverage line and reason), incl. P10's partial-coverage records and P5's
`--fpx` multisets (EOS1_eosB.md). The coverage audit found 4 more real differences, fixed and re-proved:
BirdCtrl::UpdateFlock's z squaring (P5's "53-bit exception" withdrawn), SoundSourceCtl::Action's first-frame
source index, SoundSourceCtl::ApplyVolume / ::Create's volume product order (1 ulp at 24-bit), and
CStaticObject::Collide2's cell walk, which now keeps the original's bug of walking only the first x column
(EOS1_eosB_sh3collisions.md). Documented
SNaN-only difference: SimSpawn (Sim/Amun.h) copies positions with integer moves where the original uses the
x87 (a stage 3 candidate). Final check (2026-11-25): build_all_dlls 27/27 built and PASS, 6,594 MATCH +
705 FUNC-EQ, DIFF 0; re/tests pass (the byte-layout relink bounds of EnvSim, Multiplayer, SH3Sim and Utils
rebaselined for the stage 1 fixes); sh3.exe byte-identical (302e838e).

## Phase B work packages (review / FUNC-EQ, in parallel on disjoint sources)

Each package owns its images' sources and their `func_eq/<image>.json`, works on `build_all_dlls.py` output
of its own (private OUT, `--only` its images; dependencies are rebuilt there) and records FUNC-EQ as Kernel
did (review verdict + emucheck with reads compared, bool coverage, KERNEL_ASSESSMENT.md sections 9.3 / 10).
**Shared headers** (owner in brackets; a change must be code-neutral for every other image, verified by
sh3match / ltcgmatch over all their TUs and by build_all_dlls + check): `Kernel/Kernel.h`,
`KernelImpl*.h` [frozen: Kernel done]; `property/property.h` [P1]; `MessageNet/IMessageNet.h` [P1];
`FileManager/*.h` [P1]; `StateMachine/*.h` [frozen]; `Utils/*.h` incl. `TRuntime.h` [P3]; `SimData/*.h`
[P3]; `Menu/Gui/Dials.h` [sh3.exe scope, read-only for DLL packages]; `Sim/*.h` [P8].
**Order constraints:** P3 (Utils / SimData headers) before any package that needs a header change there
(EnvSim, SH3Sim, MissionEngine, Multiplayer use them); otherwise all packages can start at once. A package
that changes no shared header has no order constraint.

| package | images / TUs | DIFF (n / bytes) | notes |
|---|---|---|---|
| P1 | MissionEngine, movietex, BezierWaypoint, anim, FileManager, MessageNet, LipsSync, EventCamera | 17 / ~13 KB | the "done or nearly" group; also the FileManager native features |
| P2 | CameraManager, CameraBehavior, StateMachineCtl, SH3Sound | 32 / ~14 KB | CameraManager's 3 STUB; SH3Sound native plan |
| P3 | Utils, EffectManagers, SimData | 52 / ~19.6 KB | owns the Utils / SimData headers; SimData STUB (CSimData ctor); EffectManagers' unannotated 4.7 KB |
| P4 | Particles, EnvSim | 62 / ~56 KB | Particles' FastParticleGenerator lead; EnvSim SEnvMgr.cpp 34 / 22 KB (native plan: Animate) |
| P5 | SH3Controllers | 40 / 25 KB | 21 TUs with DIFFs, 1 STUB (Lod::BeforeRender) |
| P6 | SH3Collisions A: ColisionableObject, DamageEffects, Explossive, ObjectRemains, RestrictMovement, SinkingEffects, StaticObject, TerrainCollider | 61 / ~26 KB | native plan: HitDamage (then the Kernel GWX filler goes) |
| P7 | SH3Collisions B: SH3ColManager, SH3CollisionEffects, SH3ZonesCtrl, SH3ZonesProps, DamageMessages | 58 / ~29 KB | |
| P8 | SH3Sim units: Sim, Airplane, CostalDefense, Hydro, Ship, Submarine, SimUnit, Extensible, Funnel, Sensor, SimLabel | 77 / ~35 KB | owns `Sim/*.h`; LTCG (ltcgmatch; one inline budget: KERNEL_ASSESSMENT.md 9.2) |
| P9 | SH3Sim weapons: BoldsLauncher, Cannon, DCRack, Hedgehog, KGun, Searchlight, SubTorpedoSys, Turret, Bold, Bomb, DepthCharge, Shell, Torpedo, LuTorpedo, FaTorpedo, AcousticTorpedo | 82 / ~50 KB | native plan: Reload |
| P10 | SH3Sim AI + net: AIAirplane, AICostalDefense, AIFight, AIHumanSub, AIShip, AIUnit, SimMessages, SimNet, SimNetEx | 103 / ~48 KB (+ the inlined MISSING) | native plan: Detect / vf41-42; SimNetEx 24 of 28 DIFF |
| P11 | Sound: libogg / libvorbis / mpglib from their public sources (Q10 b), the EAX glue and wave reader | 41 + the libraries | the version must be identified first (2026-12-17: mpglib replaced by dr_mp3, libogg / libvorbis updated to 1.3.6 / 1.3.7) |
| P12 | Multiplayer: the ubi.com online part as a graceful stub keeping LAN (Q10 c), the 39 undefined names | 15 + stub | |
| P13 | Intro.dll from scratch | whole DLL | independent |

P8-P10 share one LTCG link (SH3Sim): they edit disjoint TUs but every MATCH proof is of the whole link, so
each package re-runs ltcgmatch over all 36 SH3Sim TUs before finishing (the inline budget can move other
packages' functions; KERNEL_ASSESSMENT.md 9.2).

## x86_64 audit list (stage 3; recorded only, nothing changed)

Pointer-size assumptions noticed while writing the recipes (a first pass by grep, to be completed per
package): **inline asm** (`__asm`) in Kernel/Math.cpp (627, 639), MessageNet/MessageNet.cpp (20, 57) and the
FITTED SimData/Placeholder.cpp (dead code: drop); **pointers stored in int fields** in SH3Sim (AIFight.cpp
524 / 549 `u->m_nA0 = (int)this`, AIShip.cpp 258 / 273 `m_nC = (int)this`, 17 such casts in SH3Sim) and one
each in Kernel and StateMachineCtl; **fixed-offset views** (`FLD` / `FLDP` / `(char *)x + 0x..`) of
engine objects: Kernel 111 sites, SH3Controllers 161, SH3Sound 123, SH3Sim 111, camera 29, EventCamera 25,
EnvSim 21, SH3Collisions 16, Sound 14 (every offset assumes 4-byte pointers and the 32-bit layout of
Kernel.h's classes); **raw struct / buffer I/O** (`fread` / `fwrite` / `ReadFile` / `WriteFile`):
FileManager 17 sites, Multiplayer 11, Sound 7, Kernel 5, EnvSim 2, SH3Sound and SH3Controllers 1 each (to
check whether pointer fields are read or written with the struct); **sizeof(pointer)** arithmetic:
SimData 7, EnvSim 4, LipsSync 2, Particles 2, SH3Controllers 1; the save / network message streams
(MessageNet CMsgStream, SimNetEx's Serialize helpers) write 32-bit ids, not pointers, as far as read;
vftable layouts (`Kernel.h` and the plugin headers) and the `sRuntimeClass` tables are ABI shared with
sh3.exe and the plugins, so all images move to x64 together.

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
