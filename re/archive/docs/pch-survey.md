# Precompiled-header survey (2026-11-04)

Question: which rebuilt projects were compiled with an AppWizard precompiled header (`stdafx.cpp`
/Yc, every other TU /Yu"stdafx.h")?

Why it matters: /Yu changes cl's emission order. PCH inlines get their IL at the end of the TU,
which moves `??_G`, `operator delete` users and similar into the end phase (cl-emission-order.md).
sh3.exe's Pages and Multiplayer's two std::string TUs are already compiled /Yu.

Tool: `python re/tools/pch_survey.py [--json OUT]`, one row per build.json project.

## Evidence

* **Rich header.** Count the C++ objects of cl 13.10.3077 (prodid 0x60) and compare that with the
  project's TUs. Every plugin's count is its own TUs + 1, and the +1 is a msvcrt.lib C++ object
  (e.g. EventCamera: EventCamera.obj, EvLaunch.obj, Placeholder.cpp, plus 1 CRT object = 4).
* **Code-less objects.** A TU that our reconstruction carries only to reproduce the Rich count
  (`Placeholder*.cpp`) stands for an original object that left no code or data after /OPT:REF.
  That is exactly what an AppWizard `stdafx.obj` leaves.
* **Code.** Emission-order signatures as in cl-emission-order.md: `??_G` and PCH-inline users in
  the end phase. These are already modelled per project in the existing order fits; see the
  project docs.

**Caveat (coordinator, 2026-11-04).** DrawLib is byte-identical without any PCH modelling. A code-less
stdafx.obj therefore shows that a /Yc object existed, not that /Yu changed the codegen. /Yu only
matters where the TUs use PCH inlines (header inline functions, templates, implicit members of PCH
classes) whose deferral moves the emission order.

## Table

| project | image | TUs (ours) | code-less objects (placeholders) | StdAfx.h | /Yu in build.json | class |
|---|---|---|---|---|---|---|
| SH3 (Pages) | sh3exe | 5 + Pages | - | Pages/StdAfx.h | yes (14 page TUs) | **already /Yu** |
| Multiplayer | multiplayer | 14 | - | yes | yes (FileTransfer, LobbyRemote) | **already /Yu** (partly) |
| EffectManagers | effectmanagers | 8 | - | yes (8 TUs include it first) | no | StdAfx include-only (fitted) |
| LipsSync | lipssync | 6 | Placeholder | yes (2) | no | StdAfx include-only (fitted, PCH volume) |
| MessageNet | messagenet | 6 | Placeholder2 | yes (5) | no | StdAfx include-only (fitted) |
| MissionEngine | missionengine | 3 | Placeholder | yes (2) | no | StdAfx include-only |
| SimData | simdata | 13 | Placeholder | yes (12) | no | StdAfx include-only (volume pins) |
| StateMachineCtl | statemachinectl | 9 | Placeholder1 | yes (8) | no | StdAfx include-only (FITTED `<fvec.h>`) |
| Utils | utils | 16 | Placeholder3 | yes (3) | no | StdAfx include-only (fitted) |
| anim | anim | 3 | Placeholder | no | no | **likely /Yu** (one code-less object) |
| BezierWaypoint | bezierwaypoint | 2 | Placeholder | no | no | likely /Yu |
| CameraManager | cameramanager | 3 | Placeholder | no | no | likely /Yu |
| DrawLib | drawlib | 4 | Placeholder | no | no | likely /Yu |
| EventCamera | eventcamera | 3 | Placeholder | no | no | **likely /Yu** |
| FileManager | filemanager | 11 | Placeholder | no | no | likely /Yu |
| movietex | movietex | 2 | Placeholder | no | no | likely /Yu |
| Particles | particles | 3 | Placeholder | no | no | likely /Yu; /Yu with Kernel.h is order-equivalent to the fit, not applied (cbp pass) |
| property | property | 2 | Placeholder | no | no | likely /Yu |
| SH3Sound | sh3sound | 14 | Placeholder | no | no | likely /Yu; no PCH improves the order (cbp pass) |
| Sound | sound | 11 | Placeholder | no | no | likely /Yu |
| StateMachine | statemachine | 2 | Placeholder | no | no | likely /Yu: the Rich header has two code-less C++ objects |
| EnvSim | envsim | 23 | Placeholder1, 2 (+) | no | no | likely /Yu (more than one code-less object) |
| SH3Collisions | sh3collisions | 22 | Placeholder1, 2 (+) | no | no | likely /Yu (more than one code-less object) |
| CameraBehavior | camerabehavior | 22 | Placeholder1, 2 | no | no | /Yu tested and rejected: no PCH improves the order (cbp pass) |
| SH3Controllers | sh3controllers | 42 | none named (Rich 47 C++) | no | no | undecided: 4 objects not explained by name |
| Kernel | kernel | 10 (/GL) | - | no | no | not /Yu: LTCG objects, no code-less object |
| SH3Sim | sh3sim | 37 (/GL) | - | no | no | not decidable from the Rich header (LTCG) |
| Mission, Menu, menubase, sh3commands, game, Sensors | sh3exe | - | (one Rich header for the whole exe) | no | no | **not /Yu-shaped** (code evidence, see below) |

**sh3.exe libraries (2026-11-04, from the original emission order).**
* **The test.** Under /Yu with EngOperators.h in the PCH, `operator delete` has its IL at the end of the TU,
  so every `??_GX` waits for it and heads the end phase. In the Pages originals `??_GX` therefore follows
  unrelated in-place functions. Without a PCH, `??_GX` comes right after X's constructor, which is its
  first vftable user, with only X's vftable-only inlines in between.
* **Result.** Every library has TUs with that non-deferred shape: ctor immediately followed by `??_G`
  (or by `??_E`, `??_G`). The tool is `build/pchacc/gshape.py`, now deleted; it is easy to rewrite from
  the progress reports.
  * **sh3commands:** SH3Commands 0x50fa50 -> 0x50fb90 (last function); InOutCmd 0x517500 -> 0x517570.
  * **menubase (menucontrols):** MenuEditBox 0x4d5780 -> 0x4d5860; MenuListBox 0x4d5960 -> 0x4d5b90;
    MenuStatBmpArray 0x4d4b70 -> 0x4d4c40.
  * **Menu:** ListModelCtl 0x4af200 -> 0x4af2c0; SaveMsgs CSaveGameDataMsg 0x4959d0 -> ??_E -> 0x495a20.
  * **game:** Terrain CTerrainSector 0x509230 -> 0x509670; gameinfo CGameInfoMsg 0x4e41f0 -> 0x4e4280;
    scene CGameSim 0x4daba0 -> 0x4db060.
  * **Sensors:** CSensorsCtl 0x518670 -> 0x5186e0, with 4 functions after it.
  * **Mission (analysis only):** MisContacts CContactsManager 0x4b2e80 -> 0x4b2f60; MisFight
    CGunCrewTask 0x4c2200 -> 0x4c2260; MisUnitsDestroyed 0x4c8250 -> 0x4c8350; MisNet, every message
    class ctor -> ??_E -> ??_G (0x4c66c0..0x4c74b0).
* **Caveat.** This rules out a PCH that contains EngOperators.h's inline `operator delete`. A PCH without it
  is not excluded, but then nothing in it would defer `??_G`. The few long ctor..`??_G` spans
  (MapTools CMapPoint, NavMap CMapView, scene CUnitInstance) have other known causes (implicit dtors,
  late inline callees) and are not /Yu evidence on their own.
* No trial was made (nothing to gain): Menu's Gui/Dials order was fixed under /Ob2 with a definition order instead.

"StdAfx include-only" means the TUs include a fitted StdAfx.h as an ordinary header, without /Yc-/Yu.
Its include set was tuned for emission order and PCH volume, but /Yu's end-phase deferral is not
modelled.

## Trials (my own plugins, minimal FITTED StdAfx through build.json "pch")

The trial setup:
* StdAfx.h holds the TUs' common first includes, StdAfx.cpp is the /Yc source, and every TU's first
  include becomes StdAfx.h;
* each TU's line count is kept (no `__LINE__` change);
* the Placeholder object still stands for stdafx.obj.

| project | before | /Yu | kept |
|---|---|---|---|
| EventCamera (EventCamera.cpp, EvLaunch.cpp; StdAfx = `<math.h>` + EventCamera.h) | 11,495 | 14,943 | no |
| anim (Anim.cpp, ExtAnim.cpp; StdAfx = `<string.h>` + anim.h) | 3,220 | 8,233 | no |

* Both get worse. Their emission order is already fitted to the non-PCH model: late inlines,
  definition order, the out-of-line ctor/dtor placement and the item-28 names.
* /Yu moves every PCH inline user into the end phase, which those fits do not expect.
* A /Yu conversion is therefore not a cheap switch for a fitted project. It means re-deriving the
  order fits under /Yu, which has paid off where the order was still unexplained (Pages).
* **Candidates for a full /Yu re-derivation:** projects whose remaining residue is mostly
  unexplained emission order with a code-less object, e.g. EventCamera's vftable runs,
  SH3Controllers and the sh3.exe libraries.

## Pilot: full /Yu re-derivation of EventCamera (2026-11-04)

* **Setup.** In-tree with a backup, because a scratch copy outside `E:\ubi_projects` changes the
  `__FILE__` of the header inlines.
  * EventCamera.cpp and EvLaunch.cpp are /Yu StdAfx.h, with StdAfx.cpp as the /Yc source.
  * Line counts are kept, and the Placeholder object stands for stdafx.obj.
* **The PCH's include set decides the outcome:**

| StdAfx.h contents | residue |
|---|---|
| `<string.h>`, `<math.h>` | **11,495** (byte-identical to the non-PCH build) |
| + Kernel.h, property.h | 12,732 |
| + EventCamera.h | 14,945 |
| + FileManager.h, Utils.h | 14,949 |

* **Conclusion.** The image is consistent with an AppWizard stdafx.h holding only CRT headers,
  which makes /Yu codegen-neutral: no PCH inlines. Every engine or project header added to the PCH
  defers its inlines and breaks the original order, and removing the existing fits does not
  recover that.
* Not adopted: no gain, and it would add a FITTED construct.
* For the other "likely /Yu" projects, the same is the default expectation: a CRT-only stdafx.
  /Yu is only worth modelling where the original order shows engine inlines in the end phase, as
  in the Pages.
* `ss_scratch.py` copies of projects whose header inlines carry `__FILE__` (here EventCamera.h)
  differ from in-tree builds, because the copy is not under the `E:\ubi_projects` junction. Its
  residues are not comparable (EventCamera copy 13,958 against 11,495 in-tree).

## cbp pass (2026-11-04): CameraBehavior, Particles, SH3Sound under /Yu, judged by emission order

Tools: `cbp_scratch.py` (scratch copy, every TU `/Yu`, StdAfx.obj in a Placeholder's Rich slot),
`cbp_order.py` (per-object function order against the original, ICF-aware) and `cbp_relsearch.py`
(an order-first include-list search).  Each layout links StdAfx.obj when its project's build.json has a `"pch"`
block (camerabehavior_src.py, particles.py; sh3sound.py then leaves `/Yu` to sh3match).  The acceptance rule:
a PCH is kept only if the order improves, not the residue alone.

| project | baseline (scratch) | best by order | best by residue | verdict |
|---|---|---|---|---|
| CameraBehavior | 65,132 / 110 of 377 out | 63,961 / 107 | 62,099 / 110 | **rejected**: changes are mixed per TU (math.h breaks HideObj, RestrictedRotation, Spherical), the residue gains have no order gain (one dead `??2` COMDAT per object under /Yu); details camerabehavior.md "cbp pass" |
| Particles | 42,060 / 16 of 48 | 16 (every variant) | 41,981 (windows.h, Kernel.h, property.h) | **equivalent, not applied**: Kernel.h in the PCH, without `KERNEL_DEFER_OPERATORS`, the TUs' trailing `operator delete` and ParticleGenerator.h's own placement new, gives exactly the current order (42,058). /Yu explains the fitted "operator delete at the end of each TU" device, but it gains nothing and would swap one fitted construct for another |
| SH3Sound | 49,468 / 53 of 192 | 53 | 48,564 (string.h, Kernel.h) | **rejected** again (confirms the 2026-10-29 revert): residue -0.9..-1.7 KB with the order unchanged or worse (54) |

In all three, the CRT-only StdAfx.h relinks byte-identically to the non-PCH build (the pilot's "codegen-neutral"
case). So the code-less Rich objects stay consistent with an AppWizard stdafx.obj, but no PCH content
reproduces more of the original's order than the current non-PCH sources.

## Pages richer-PCH trial (2026-11-10): "the original PCH held more" tested and rejected

Question: would a richer Pages PCH explain more of the original emission order? Candidates were
`<math.h>`, PageNetSync.h, and every page header through MenuPages.h. The trial was prompted by
PageNetSync, whose leaf block, run before the ctor, cannot come from TU-local edits (Pages
TU_MAP.md, 0x4856b0 note).

Method:
* Private copy of silenthunter3 + lib.
* sh3match on all 83 Pages TUs, with reports in a private dir and the objects kept.
* fullcheck logic as build/ra/fullcheck.py.
* B = the copy as the tree is (23 /Yu users).
* Every composition makes all 83 TUs /Yu users. All figures are deltas against B, so the
  absolute-`__FILE__` difference of an out-of-junction copy cancels out.

The compositions (StdAfx.h + ...):

| run | added to StdAfx.h | compile FAIL |
|---|---|---|
| C0 | nothing | 4 |
| Cm | `<math.h>` | 4 |
| C1b | `<math.h>`, PageNetSync.h | 4 |
| C1 | `<math.h>`, PageNetSync_ext.h, PageNetSync.h | 21 |
| C2 | `<math.h>`, ../MenuPages.h | 37 |

* The 4 failing everywhere: PageLoadCareer, PageMuseum, PageRecognitionManual and PageTransfer
  (EUnitType / IsOrdnanceType redefinitions).
* C1 fails through PageNetSync_ext.h's CFontBase view.
* C2 fails because the page headers disagree with the TUs' own class views. Among the failures are
  9 current users (Credits, IngameOptions, UboatUpgr, Console, RadioMessages, GuiEventCamera,
  Exterior, 20mmGun, 37mmGun).

Results on the TUs that compile in all of B, C0, Cm and C1b:

| group | B | C0 | Cm | C1b |
|---|---|---|---|---|
| 23 current users: matches lost / inversions / fullcheck OK | - / 2 / 21 | 0 / 2 / 21 | 0 / 2 / 21 | 0 / 2 / 21 |
| 56 non-users made users: matches lost / inversions / fullcheck OK | - / 128 / 5 | 3 / 131 / 3 | 3 / 127 / 3 | 2 / 127 / 3 |

* **C2 on the 46 TUs that compile in every run:**
  * users: 2 -> 3 inversions, fullcheck OK 11 -> 10;
  * non-users: 74 -> 77 inversions, fullcheck OK 2 -> 1, 2 matches lost.
  * Not close, so no smallest subset was searched.
* **Match losses as users:**
  * PageSingleMission 0x454d20 and PageVideosettings 0x471cd0 (ordinal-pinned): every
    composition;
  * PageCareerMain 0x44fe50 (ordinal-pinned): C0 and Cm.
* **fullcheck:** PageBackground and PageStatus drop to `--`; no TU newly passes.
* **PageNetSync (non-user, 9 inversions):**
  * C0: 8. Cm, C1b, C1 and C2: 7.
  * /Yu removes 0x485650 and 0x485730. PageNetSync.h in the PCH adds nothing beyond `<math.h>`.
* **PageNetClassament:** 0x48f770 and 0x48fa10 are unchanged in every run.
* **PageNetSession (non-user, 10):**
  * as a user: 12 (C0, Cm, C1b), 17 with 6 matches lost (C1), 14 with 1 match lost (C2).

Verdict: rejected. No composition explains more of the originals' order. The current fitted
StdAfx.h stays, and PageNetSync stays a non-user. The all-page-headers hypothesis cannot be judged
until the page headers agree with the TU-local views.
