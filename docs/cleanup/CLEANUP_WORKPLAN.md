# Stage 3b cleanup: work plan

**Moved 2026-12-08 (the user's decision):** the cleanup is done on `SH3-Modernization`, not on the separate VC7.1
branch `SH3-Premodernization-Cleanup` planned on 2026-11-29 (that branch keeps the first version of this plan; it is
not merged). The reasons: no catch-up merge of 99 SH3-Premodernization commits and no later merge back; the
VS2022-only devices go in the same pass; and the images are SSE2 now (STAGE3_PLAN.md, 3b float model), where a source
edit that changes register allocation no longer changes float results (section 1).

**Scope:** items 1-4 of stage 3b's cleanup list (STAGE3_PLAN.md), plus the VS2022-only devices (section 2.5), which
replaces WP9:

1. the byte-matching devices;
2. member names instead of fixed offsets;
3. warnings and explicit conversions;
4. general tidying.

**The rule:** observed behaviour stays exactly the same **as the VS2022 SSE2 build before the cleanup** (the accepted
behaviour since 89f7e6a5 .. 02c643bf). Not "within tolerance": every float result bit for bit, every random draw,
every decision. Changes that would alter behaviour, even fixes of real bugs, are listed (section 6) and left out;
each needs its own decision.

Not here: modern C++ beyond what the cleanup needs, and the other behaviour changes of 3b (snapshot saves, ASLR, `/MD`
for StateMachine / Intro, a particle random generator).

The numbers below come from a read-only inventory of commit `d080e27` (2026-11-29; scripts and raw results in
`%TEMP%\claude\cleanup_inv\`), taken on the VC7.1 line; C0 redoes the counts on SH3-Modernization's HEAD (the v2.2
merge added code, the port added `#if _MSC_VER` blocks).

---

## 1. "The same behaviour", and how it is proven

**Under SSE2 (the VS2022 images, the baseline of this branch's cleanup)** every float operation is rounded to its
type (`float` or `double`) wherever the compiler keeps the value: in an XMM register or a memory slot, the result is
the same. So a renamed member, a merged class declaration or a removed placement device can change register
allocation and code bytes without changing a result. What still changes results: the order or grouping of operations,
a changed type (`float` against `double` intermediates), a call inlined or not where the compiler returns floats in
`st0` (x86 under `/arch:SSE2` returns `float` / `double` on the x87 stack; with `_PC_53` that rounds like SSE2 for
`double`, but a `float` return rounded once more or once less can still differ: V2 decides), FMA contraction
(off: `/fp:precise`, no `/arch:AVX2`), and reads of uninitialised memory (section 3). The VC7.1 analysis below is
kept because it explains the devices; under SSE2 most of the "high risk" ratings of section 4 drop to "medium".

**Under x87 (the VC7.1 build, the frozen reference only, section 5):** with x87 code, any change to what the compiler sees (an expression's spelling, a dead local removed, an inline
changed, a raw offset replaced by a member, even a declaration added to a header) can move a float temporary between
an 80-bit register and a 32- or 64-bit memory slot. That changes results in the last bits, and a last bit can flip a
decision (STAGE3A_WORKPLAN.md on SH3-Modernization, sections 6.3-6.5: a particle timer that changed the AI's random
numbers; a heading rounded once more that moved units by tens of metres). `DoFrame` sets `_PC_64`, so the full 64-bit
mantissa is in play. A header edit can perturb TUs that were never touched: `SH3/CrewData.h` records that one new
declaration in `GameShared.h` flipped frame-slot ties in `PageNavalAcademy` and `PageVideosettings`.

So every change is proven, at the strongest level that applies:

| Level | What | Tool | Proves |
|---|---|---|---|
| **V1** | Object identity per function: the VS2022 build before and after with the same flags; compare every COMDAT function's bytes and relocation targets (`/Gy` objects; with `/GL` the LTCG output, compared per function from the images and their maps). When lines move, the `new(__FILE__, __LINE__)` / EngAlloc line immediates change; EngAlloc ignores them (Kernel/Object.cpp:16), so those pushes are masked (or the `#line`s keep them). | a per-function compare script (to write, task C0), on dumpbin / the `coff` reader | identical code = identical behaviour, by construction |
| **V2** | Bit-exact differential test: the changed functions built before and after, fed the same inputs, every output compared with **zero** tolerance. | `src/tests/diff/run_diff.py` (on this branch), with a before-against-after mode (C0): both columns VS2022 | identical results where code differs |
| **V3** | The whole game: the same new mission in the before and after builds; `[Debug] StateDump` (bit-identical apart from timestamps), `RandomLog` (the same draws by the same modules), `MessageLog` + `SimDataIDs.log`; plus the export / import / vftable check of the DLLs against the baseline, the native suites (both toolchains while VC7.1 still builds), the save / ini comparisons | the debug switches and their compare tools (on this branch) | nothing observable moved |

The baseline for every comparison: `build\cleanup_base\`, the VS2022 Release images, maps and objects of the commit
the cleanup starts from (written in `BASE_COMMIT.txt` there; built in C0). E: has about 3 GB free: the baseline keeps
images, maps and objects only, no PDB copies beyond what V1 needs.

**Per change:** V1 always. Where V1 shows a function's code changed: V2 for that function if it touches floats (or
the change is reworked until V1 is identical). V3 after every batch (task group), and the user's in-game check at the
milestones (section 5). A change that cannot be made bit-identical is dropped and recorded.

**Header edits:** V1 covers every TU that includes the edited header, not only the edited function.

---

## 2. Inventory

### 2.1 Item 1: byte-matching devices

| Kind | Count | Risk under the rule | Plan |
|---|---|---|---|
| `FITTED` markers (comments) | 1,889 lines in code (2,207 with docs), 458 files; 432 of them naming / provenance only | none (comments) | rewrite or remove with the device they describe; naming-only ones become plain comments (C1) |
| empty "late" inlines (`PV_Late`, `RM_Late`, `NS_L1`...`NS_L9_8`, `MN_L1`...) | 52 kinds, 173 calls (SH3 67, Mission 49, sh3commands 18, Menu 16, game 15, menubase 8) | emission order only | remove, V1 (C2) |
| dead references `if (0) ...` | 18 | emission order only | remove, V1 (C2) |
| binder-name `#if 0` blocks | 7 | none | remove (C1) |
| naked / dead ICF nodes (`FittedIcfNode31/32`, `SimDataFittedIcfNode16/106`, `IcfFit...`) | about 7 | none (`/OPT:REF` drops them) | remove, V1 on the survivors (C2); keep Multiplayer/IcfFolds.cpp's real definitions (move them) |
| `Placeholder*.cpp` | 29 files (31 recipe entries); 10 empty, the rest dead code for phantom imports, ICF keys, `.reloc` size | none for code, **but** some keep imports: Multiplayer/GameServiceSDK's `g_GSSdkKeep[]` (13 imports, 4 functions), CameraBehavior Placeholder2 (a CameraManager.act import) | remove the empty and dead ones (C2); **keep** the import-keeping ones (a changed import set can change DLL load / init order: a behaviour risk; section 6) |
| byte-matching defines (build.json) | 14 kinds (table in 2.1.1) | integer code, emission order, import tables | one define per commit, V1 + check_dll (C3) |
| PCH placement tricks | 10 per-TU PCHs in SH3, the Pages StdAfx PCH (47 users), SunHalo_pch, InOutCmd StdAfx, recipe `pch` entries in 8 DLLs | emission order, imports; PageNetSync needs `NETSTREAM_OOL` / `PAGENETSYNC_OOL` (from its PCH); PageNetSession_pch.obj keeps 52 MSVCP71 imports; PageComMain's PCH ties ATL import order | per TU, V1 + check_dll (C3) |
| zero-trip loops / pin macros (`GI_SCS_PINS`, `GI_RCF_PINS`, `PB_SCD_PINS`, `PB_UO_PINS`, `MG_DL_PINS`, `UA_FL_PINS`, `PA_SE_PINS`, SeaFFT.cpp:27, TerUtils.cpp:481, Platforms.cpp:714, RandomUnits.cpp:384) | 11 sites, 9 files | **high in float functions** (SeaFFT, TerUtils, MapGrid): they steer register allocation | last (C7); V1, else V2; drop if not bit-exact |
| dead locals / dead stores (PageUboat.cpp:2903: 620 locals; gameinfo.cpp `GiPadA/B`: 3,580 stores in `Serialize`; gameinfo.cpp:1211 `bool none[6]`) | 3 functions | same mechanism | C7 |
| pinned matches (`re/tools/data/pinned_matches/sh3exe.json`) | 12 functions; float ones: CrewAI `SelectAttackTarget`, MapGrid `DrawLabels`, UboatAces `FillList` | high in the float ones | C7 |
| `volatile` | 93 lines, 37 files: **about 75 carry float behaviour** (they reproduce the original's float32 rounding: Kernel ActionOrder / Kernel.cpp / Math.cpp, EnvSim, Particles, SH3Controllers, SH3Sim), 1 real (Multiplayer/Master.cpp:293), **about 13 integer length devices** | the float ones are behaviour | **keep** the float and real ones (they become documented "keeps the original's rounding" sites); remove the 13 integer ones, V1 then V2 if the function has floats (C2 / C7) |
| `__declspec(noinline)` (197) / `__forceinline` (271), `#pragma inline_depth` / `auto_inline` | | inlining decides where floats are rounded | **keep** Kernel's (Object.cpp:738-748: summation order); review the rest per function, V1 (C7) |
| `#line` directives | 99 in about 80 TUs | none at runtime (`__LINE__` feeds EngAlloc, which ignores it, and `ENG_STATIC_ASSERT` names) | remove late (C9), V1 with line masking; they also make every compiler line number "logical" |
| link devices: `/FORCE:MULTIPLE` (CrewAI's four in-TU copies), 3 alias fillers (`CTDC::Destroy`, `MenuFontMetrics::GetTextWidth`, `g_CrewData`), implibdata import libraries, `/OPT:WIN98` (4 DLLs), `def_name` (3 DLLs) | | which duplicate body survives (link order); `g_CrewData` is the CrewData overlay | `/FORCE:MULTIPLE` goes with the CrewAI copies (C7); `g_CrewData` with the overlay (C6); `/OPT:WIN98` and the import libraries: V1 / image compare (C3) |
| duplicate out-of-line definitions across objects | about 50 names (41 SimData `??_E` with a different StdAfx.obj copy; `CNetStream::SerializeByte` 102 vs 29 bytes; `MenuPage::CloneItem`; ...) | link order picks the copy | each checked; unify (C5) |
| matching tooling under `re/` | 456 tools; the functional build imports 39 of them; about 417 matching-only, plus re/layouts (50), most of re/tests, re/docs, pinned_matches, func_eq, TU_MAP.md files | none (tooling) | extract the build logic still inside matching tools (`sh3match.find_build_json` / `tu_flags` / `compile_tu`, `ltcgmatch.compile_gl`, `build_cp.compile_cp`, `build_sh3exe.write_filler` / `compile_rc`, `relink.run_link`, `progress.image_counts`) into a small build library, then move the rest to `re/archive/` (C10). The archive keeps the reconstruction repeatable from tag v1.3 |

#### 2.1.1 The byte-matching defines

| Define | Selects | Removing it |
|---|---|---|
| `KERNEL_DEFER_OPERATORS` (11 modules; plus file-level `#define`s in 26 files) | EngOperators.h included late: `??_G`/`??_E` emitted at TU end | emission order |
| `PROPERTY_NOINLINE_CSTRPROP_CTOR` (8 modules) | an in-class noinline `CStrProp` ctor instead of the property.dll import | integer code, import table |
| `PROPERTY_NOINLINE_GROUP_CTORS` (4) | noinline in-class `CGroupProp` / `CArrayProp` ctors | integer code |
| `TRUNTIME_PLAIN_NEW` (2) | plain `new` instead of `new(__FILE__, __LINE__)` | none |
| `TRUNTIME_CFG_ALL_FIRST` (2) | the store order of two members in a ctor | none |
| `TRUNTIME_ACCEPT_EXPR` (3) | `Accept` as one expression | none |
| `MSGNET_INLINE_SIDNET_EQ` (3) | a local noinline `SIDNet::operator==` | none |
| `MSGNET_INLINE_ISAVELOAD_DTOR` (3), `MSGNET_INLINE_IBASEOBJECT_DTOR` (1) | inline virtual dtors instead of imports | vftables / imports |
| `KERNEL_CTL_DTOR_SPEC=__declspec(noinline)` (2) | in-class noinline controller dtors | none |
| `KERNEL_PLAIN_SMATERIAL_CTOR` (2) | a plain `sMaterial` ctor declaration | none |
| `KERNEL_INLINE_AUTOPOINTER_COPY` (1) | an inline `sAutoPointer` copy ctor instead of the import | none |
| `KERNEL_IMPLICIT_SCONTROLLER_DTOR` (1) | no user-declared `sController` dtor | none |
| `SH3_COMMAIN_OB2` (+ the TU's `/Ob2`) | real `/Ob2` inlining instead of explicit `CAtlArray` specialisations | integer code; the `/Ob2` flag stays |
| `BeforeRender=Render` (CameraBehavior) | **not a device:** it names an exported slot | keep (or rename with check_dll) |

**Not devices, must stay as they are:** every module's optimisation flags are the original's and decide inlining, so
they decide x87 rounding: `/O2`, `/O2 /Ob1`, `/O2 /Ob2`, `/O1` (LipsSync), `/GS`, `/MT`, `/GL` (Kernel, SH3Sim). No
`/EHsc` either (VC7.1 /W3 already shows C4530 at 22 sites; adding it changes frames). Functional defines stay
(`*_CP`, `KERNEL_MSAA`, `KERNEL_K1_ACTION_ORDER`, `STAB_*`, `CP_ENABLED`, `MOD_ENABLED`, `SIMDATA_PLACEHOLDER=1/2/3`).

### 2.2 Item 2: member names

| Kind | Count | Plan |
|---|---|---|
| raw offset reads `*(T*)((char*)p + 0x..)` | 584 (SH3 171, SH3Sim 164, Menu 46, Kernel 29, Mission 29, EnvSim 26, EventCamera 25, SH3Collisions 25, SH3Controllers 18, ...) plus 22 `(char*)this + N` | C4 / C5 |
| offset macros | 54 macros in 14 modules, 1,533 uses. On the TU's own class: `PB_AT` 437, `PB_CAREER` 33 (PageBarracks), Kernel `FLD`/`FLDP` 59, `CAMF`, `MATF`, `TEX_*`, SH3Sim `SUB_F` 92 / `SUB_D` 44 / `SUB_B` / `SUB_P` / `SUBP_*`, `TUBE_F` 45 / `TUBE_B` / `BANK_F`. On foreign objects: `FLD` in SH3Controllers 152 / SH3Sound 113 / Sound 12 / camera 24, `ENV_AT` 89, `SIMSTR` 66, `GameSim` 25, `MODCAM(I)` 64, `SHIP_F` 38, `HYD_GEO` / `SUB_GEO` / `GEO_F`, `REC_F`, `COL_*`, `SCENE_*`, `CAM_*`, `SIM_EFFECT*`, `MAT_*`, `CAMERA_LIGHTS`, `CC_FIELD`, `GPS_FIELD` | C4 (own class) / C5 (foreign) |
| literal offsets in property tables (`new C...Prop(... (void *)0x..`) | 667 of 1,026 property lines (EnvSim 171, SH3Sim 167, SH3Controllers 143, camera 68, SH3Collisions 39, Sound 39, EffectManagers 17, StateMachineCtl 11, EventCamera 6, SH3Sound 6) | **`offsetof` gives the same constant: code-identical, zero x87 risk**, each with a static assert; first, since it is the safest (C3) |
| literal sizes | 87 `mem*` / `strncpy` (Menu 21, SH3 17, Multiplayer 9, Kernel 8, SH3Sim 7, ...), 9 allocations | `sizeof`, with an assert (C4 / C5) |
| class views and duplicates | 303 class names defined in more than one file (875 definitions); **192 inside the sh3.exe tree (609 definitions): ODR violations**. Most duplicated: `CRadioReports` 16, `CSubTargeting` 16, `CTDC` 14, `SH3Commands` 12, `sUnitContact` 12, `CContactsManager` 12, `CGameSim` 10, `CMenuStrings` 10, `CGunTargeting` 8, `CGameInfo` 7, `CMisUnitsConfig` 7, `CContactSettings` 7, `CGame` 5; in SH3Sim `CSimClock` / `CSimValueSrc` / `CSimValueObj` 4-5 copies each. 236 structs with `_pad` / `_unk` arrays; 115 `...V` / `...View` structs (e.g. `CMenuGameV` → `CGame`, `CpSimView` → `CGameSim`, `CZoneTypeV` / `CZoneStateV` → SH3ZonesCtrl.h, `CSimShipView`, `sCameraView` / `sLightView` → Kernel.h) | one real declaration per class in one header, the views replaced (C5) |
| the CrewData overlay | `struct CCrewData` (SH3/CrewData.h) laid over 64 separately defined globals (game/gameinfo.cpp:6239-6315, `g_CrewRanges` .. `g_5fd918`), tied by the link alias and 46 `#define g_x g_CrewData.y` lines, 346 references; smaller views of the same kind (`g_awardedMedals`, `g_UboatTypes`, `g_CrewQuota`, `g_SubTypeNames`, `g_5fd854`). Works only because VC7.1 lays the globals out in definition order | **unsafe to edit piecemeal:** made one real object in one step (C6), checked with V1 plus the map addresses and V3 |

Estimate: of about 2,800 sites, about **1,450 can become member names directly** (the 667 property offsets via
`offsetof`; about 800 macro uses on the TU's own class once its pads are split), and about **1,350 need a class
declared, extended or unified first** (foreign-object macros; the `g_pGame->m_sim + 0x..` reads of the ten-times
redeclared `CGameSim`; the game root +0x7F8; Kernel's padded `sCamera` / `sMaterial` / `sGeometry` seen from plugins).
**None of these is automatically code-neutral** (the alias class of a load can change): V1 per function, V2 for float
functions. Renaming a member that already exists is purely textual.

### 2.3 Item 3: warnings and conversions

VC7.1 /W3 (497 functional TUs; PageNetSync.cpp fails without its PCH): 595 unique sites. C4288 272 (for-scope, see
below), C4244 126, C4003 92 (empty `CP_OPT` arguments), C4251 33, C4530 22, C4355 16, C4800 10, C4018 9, C4554 4,
C4102 2, C4805 2, C4060 2, C4533 1, C4005 1, C4806 1, C4101 1, C4700 1.
VC7.1 /W4: 1,703, beyond /W3 mostly C4100 635, C4244 210, C4510/C4610 64, C4245 55, **C4701 41**, C4706 39, C4127 37,
C4201 34, C4189 10.
VS2022 (SH3-Modernization's full build): 1,510 unique, C4291 1,114, C4244 149, C4003 93, C4595 51, C4251 33, C5033 32,
and small groups.

| Kind | Code-identical fix? | Plan |
|---|---|---|
| implicit conversions (C4244, C4245, C4267, C4800 `!= 0`, C4310) | **yes, if the explicit cast sits exactly at the implicit conversion point**; casting a sub-expression changes rounding | C8, V1 |
| signed / unsigned (C4018, C4389) | yes, when the same conversion is written out | C8, V1; each checked for negative values (ListModel.h:49, PageNetClassament.cpp:124, PageNetResults.cpp:151, GameClient.cpp:881, StateMachine.cpp:1040) |
| C4554 (parentheses), C4706, C4003, C4063, C4102, C4101, C4060 | yes | C8 |
| **C4288 for-scope** (PageBarracks.cpp 223, gameinfo.cpp 49) | yes, **when the VC7.1 binding is kept** (the variable declared before the loop) | C8, V1. Note: five functions compile differently under standard scoping; one, gameinfo.cpp's Flotilla year-row search, made SH3-Modernization's VS2022 build read an uninitialised `i` (being fixed there, 2026-11-29) |
| C4291 / C4595 (placement `new` without delete; inline global operators) | the delete only adds EH cleanup in `/EHsc` TUs; making the operators non-inline changes every allocation site | C8 for the deletes (V1); the operators stay |
| C4530 | | leave (no `/EHsc`) |
| C4701 (41, Kernel 17) | **each reviewed**: if a path really reads garbage, a frame layout change alters behaviour | review only; real ones go to section 6 |
| printf formats (7 sites) | the fixes change output | section 6 |

### 2.4 Item 4: general tidying

| Kind | Count | Plan |
|---|---|---|
| placeholder member names (`m_xNN`-style) | about 1,000 names, 18,100 uses (SH3 526 / 9,137, SH3Sim 259 / 4,011, game 190 / 1,470, Menu 102 / 932, Multiplayer 103 / 703, ...); `_unk_` / `m_unk` 678 uses (Kernel 303) | pure renames, code-identical (V1); only where the meaning is known (C9) |
| address-named globals and functions | 57 `g_` / `s_XXXXXX` (463 uses), 27 `f_` / `i_XXXXXX` CCrewData fields, 70 functions with an address suffix, 45 `vfNN` slot names | renames where the meaning is known (C9); `g_5fd310` / `g_5fd30c` are marked "sic: exchanged" |
| duplicated helpers | CrewAI.cpp:2395-2403 (4 copies), 43 comments on in-TU / inline copies, Mission struct copies (`SDamageNode`, `STerrainRay`, `SUnitPos`, `SGunCtl`, `ContactSample`), SH3Sim per-TU helper classes | C5 / C7 (the CrewAI ones change SelectAttackTarget's float code: V1 + V2) |
| dead code | whole functions: essentially none; in functions: the devices above, 10 unused locals (C4189), dead labels, 8 `#if 0` blocks, 3 `_pending_*_decls.h` headers | C2 / C7 |
| stale comments | 11,091 `// FUNCTION:` / `STUB:` lines; matching narration ("the original" 1,034, register names 519, pin / sweep / pass 473, emission order 323, agent tags 255, codegen-recipes items 221, ...) | the `FUNCTION:` address lines stay (they map the source to the original binary); the matching narration goes or is shortened (C9; comments only shift `__LINE__`: V1 with masking) |
| untracked strays | `E:\SH3\CameraParams.cpp`, `CBCommon.h`, `re_tmp_gd7.txt`, `re\sh3match.py` (empty), `re\TEXMGR_dx.CPP`, `re\SubTorpedoSys.cpp` | ask the user before deleting (C1) |

### 2.5 The VS2022-only devices (added 2026-12-08; was WP9)

| Kind | Count (2026-12-08) | Plan |
|---|---|---|
| `SH3_STL_PAD` pads (VS2022's STL containers are smaller than VC7.1's; the pads keep the 1.4b layouts other modules read at fixed offsets) | 25 files | removable once item 2 has replaced the fixed-offset reads of those classes by members (C4 / C5); then C9b, V1 + V3 |
| `#if _MSC_VER >= 1900` blocks | 72 sites | each: if the VC7.1 side only served byte-matching, keep the VS2022 side alone (C9b); if it is a real toolchain difference (CRT, intrinsics, `_controlfp`), it stays while VC7.1 still builds (section 5) |
| the port's link devices (replacements of `/FORCE:MULTIPLE`, alias fillers and import libraries, STAGE3A_WORKPLAN.md WP6) | see WP6 | go with their VC7.1 counterparts (C3 / C7) |

---

## 3. Kept as they are (they carry behaviour)

* Kernel's `#pragma inline_depth(0)` (Object.cpp:738) and ActionOrder.cpp (`KERNEL_K1_ACTION_ORDER`): summation
  order, which decides results under SSE2 too;
* the `volatile float` sites (about 75): under x87 they reproduce the original's float32 rounding; under SSE2 a
  `float` is rounded anyway, so most are behaviour-neutral there. Each is checked in C7 (V1, else V2 bit-exact) and
  removed only if neutral; the rest stay with a plain comment saying what they keep;
* the per-module and per-TU optimisation flags as they are in the VS2022 projects (inlining decides where an `st0`
  return is rounded), no `/EHsc` beyond what the port already uses;
* the stack-garbage reads (WaterObject.cpp:233-239: the uninitialised `d[2]` that reaches the water shader; the real
  C4701 sites): any frame change alters the garbage;
* Menu/PeriscopeView.cpp:980's own `min` macro (it differs from `std::min` / `__min` with NaN and in evaluation);
* the phantom-import Placeholders (`g_GSSdkKeep`, CameraBehavior Placeholder2): DLL import sets and load order;
* `BeforeRender=Render`: it names an exported slot;
* the `STAB_*` fixes and switches (they are runtime-selected, not dead).

---

## 4. Order of work (task groups)

Each group: one kind per commit, V1 per commit, V3 after the group, the WP8-style report in this file.

| Group | What | Risk | Verification |
|---|---|---|---|
| **C0** | Tooling: the frozen VC7.1 reference (section 5); the baseline `build\cleanup_base\` (VS2022); the per-function V1 compare (COMDAT bytes + relocations, line-immediate masking, all includers of changed headers); a before-against-after mode in `run_diff.py` (V2, zero tolerance); a V3 script (build, then the user's mission run, then the dump / log compares); the inventory counts redone on this branch | none | the tools checked on known-identical and known-different objects |
| **C1** | Comments only: naming-only FITTED markers, binder-name `#if 0` blocks, stray files (with the user's OK) | none | V1 (masked) |
| **C2** | Code-neutral devices: late inlines, `if (0)` references, naked ICF nodes, empty / dead Placeholders, the integer `volatile` length devices | low | V1 |
| **C3** | Property-table `offsetof` (667, with static asserts); the byte-matching defines (one per commit); PCH placement (per TU); `/OPT:WIN98`, implib import libraries | low | V1 + check_dll |
| **C4** | Member names on the TU's own class: `PB_AT` / `PB_CAREER`, Kernel `FLD` / `CAMF` / `MATF` / `TEX_*`, SH3Sim `SUB_*` / `TUBE_*` / `BANK_F`, the own-class raw reads, literal sizes | medium (alias classes) | V1 per function, V2 for float functions, V3 |
| **C5** | One declaration per class: the 192 sh3.exe ODR duplicates (CGameSim, CTDC, CRadioReports, ...), the views (`...V`), the foreign-object macros (`ENV_AT`, `FLD` in plugins, `SIMSTR`, `MODCAM`, ...), the duplicate out-of-line bodies, the Mission struct copies | medium-high (header edits reach many TUs) | V1 on every includer, V2, V3 |
| **C6** | The CrewData overlay as one real object (and the smaller address views) | high | V1 + map addresses + V3; the user's in-game check of the crew / barracks screens |
| **C7** | Float-carrying devices: zero-trip loops and pin macros, dead locals / stores, the 12 pinned matches, the CrewAI in-TU copies with `/FORCE:MULTIPLE`, the reviewable `noinline` / `__forceinline` | high | V1, else V2 bit-exact; **dropped if not bit-exact** |
| **C8** | Warnings: explicit conversions at the exact point, signed / unsigned, parentheses, for-scope (VC7.1 binding kept), placement deletes | low | V1 |
| **C9** | Names and comments: placeholder member / global / function names where the meaning is known, matching narration, `#line` removal | none at runtime | V1 (masked) |
| **C9b** | The VS2022-only devices (section 2.5): the link devices of the port, the `SH3_STL_PAD` pads (once item 2 has real members), the `#if _MSC_VER` blocks whose VC7.1 side only served byte-matching | medium | V1, V2 where floats, V3 |
| **C10** | `re/` tooling: the build library extracted, the matching-only tools, layouts, tests and docs moved to `re/archive/`; BUILDING.md updated | none (the build must still produce the same images) | V1 on a full build |

**C0 status (2026-12-08): done.** The tools are in `src/tests/cleanup/` (README.md: the steps per change and per
group): `v1_compare.py` (checked: two builds of unchanged code PASS; a one-function change plus a shifted `__LINE__`
in EnvSim gives exactly that function), `run_diff.py --save-ref / --ref / --exact / --vs-images` (checked: the same
build against its stored column, 276 of 276 tables `PASS (exact)`), `v3_compare.py` (checked on hand-made files;
first real use at C1's V3), `inventory.py` (the section-2 counts on this branch). Baselines at 665cc257:
`build\cleanup_base\images\` (V1), `build\cleanup_base\diff_full\` / `diff_quick\` (V2), `build\vc71_ref\full\` /
`quick\` (the frozen 1.4b column; against it 270 PASS, 6 KNOWN DIFF, 0 FAIL, as before). One harness budget widened:
`sim.torpedo 44 kn gyro 90 deep (dt 0.0333)` scale ulp 2 -> 4 (`--quick` samples other steps and shows 3).

**C1 report (2026-12-08): done.** 511 naming-only `FITTED` markers in 181 files rewritten in place: "FITTED name /
names / file name / view / views / type" became "our ...", "names FITTED" / "is FITTED" became "names are ours" /
"is ours" (defined in docs/FITTED_AND_UNMATCHED.md: chosen in the reconstruction, the original's name unknown). The
markers that describe a device (emission order, noinline, placement, pins, helpers, stand-ins, agent pass tags) stay
for the group that removes the device. The 8 `#if 0` binder-name blocks of the matching tool removed (gameinfo.cpp 2,
GameInfoSensor.cpp 2, Locations.cpp, MineFields.cpp, scene.cpp, AI_SM_Actions.cpp: 28 lines; the line shift
reaches only EngAlloc's ignored `__LINE__` and the compile-time static-assert names). The stray files deleted (section
7). Checks: V1 PASS on all 28 images (sh3.exe rebuilt; every function identical with the EngAlloc lines masked);
V2 and V3 not needed (no function changed). Inventory: FITTED lines 1,870 -> 1,367 (the device markers), `#if 0` 8 -> 0.

**C2 report (2026-12-08, in progress).** V1 tool first (4c3629f1 and the C2 `if (0)` commit): sh3.exe is `/FIXED`
(no base relocations), so its absolute addresses are now compared by symbol from their values; unnamed read-only
constants by content (operand-sized, addresses in them by symbol), indexed table operands only as `rdata`; switch
tables entry by entry; unwind funclets and EH handler stubs through their function's unwind map (state -> funclet
code), compared for every function. Checked: the baseline against itself PASS; unchanged DLLs PASS.
*Late inlines* (2c7f9fff): 142 empty inlines removed (151 definitions, 160 declarations, 417 calls, GIS_LATE, the
empty MISNET_ORDER() calls, 4 unused declarations, their comments); V1 PASS on all 28 images.
*`if (0)` references*: all 18 removed (with the unreferenced holders NS_RdataHead / NS_Sink / CNetSinkStub, NSY_Ref,
KC_Ref). V1 PASS on 27 images; sh3.exe: three functions differ in exception bookkeeping only, **accepted by the
user (2026-12-08)**: `CMineFields::~CMineFields` and `CNets::~CNets` lose their EH frame (without the dead `insert`
the compiler sees that `Clear()` cannot throw, so no unwind entry for the members is needed; the non-exception path
runs the same calls), and `KeyCmd::LoadConfig`'s unwind map loses the state of the dead `new KeyCmd(0)` (its code is
identical; the state could never be entered). No float content, so no V2; V3 after the C2 batch.
*ICF nodes* (72ec984e): FittedIcfNode31/32 (MessageNet), IcfFitCameraManager, IcfFitSdAirplane, IcfFitSdProxyStop;
V1 PASS on all 28 images. SimData's two nodes live in its Placeholder.cpp, see the next point.
*Placeholders*: **deferred to C10 (the user, 2026-12-08).** vs/gen_projects.py already leaves every
`Placeholder*.cpp` out of the VS2022 build, so no VS2022 image contains them; only the VC7.1 recipes (re/layouts)
compile them (Rich slots, phantom imports, ICF keys). They go with those recipes when C10 archives them.
*Integer `volatile` length devices*: the 13 in 10 files (TerUtils p0 / p2 / p3, menumanagers keys, PageBarracks
plast (the loop re-reads `g_CrewRanges[cat].last` directly), PageTransfer r, SdDetect's dead load, NavMap i,
MissionGenerator enemy, CareerUtils n, GameServer more, GSRegistry ok / more). V1: exactly the 10 functions changed
(sh3.exe 7, Multiplayer.act 2: ReadUdpMessages and Receive are now inlined into Process / Poll, SH3Sound.act 1).
V2 for the float ones by `src/tests/cleanup/float_ops.py` (the SSE / x87 float operations with their constant and
global operands, before against after): all 10 SAME (DrawAttackView 258, PickTargetGroup 32, Update 17,
PageTransfer::Message 9, TryPromote 8 operations; the others none). The float-carrying volatiles stay (C7).
*Emission opt-ins and scene.cpp's Sc_L2 / Sc_L3*: GIS_EMIT_ORDER / GIS_TDELETE, MC_G_DELETE (MENUCONTROLS_CPP),
MISCONTACTS_ORDER, MISNET_ORDER (with MisNet.cpp's creator `operator delete` / `CreateObject` specialisations),
MISUNITS_ORDER (with MisUnits.cpp's two specialisations), Sc_L2 / Sc_L3 (called with 0). V1 PASS on 27 images;
sh3.exe 58 functions, **accepted by the user (2026-12-08)**: (1) exception bookkeeping only (LoadScene,
LoadMuseumScene, CSceneLoader::Answer and the deleting destructors lose unwind states / EH frames); (2) 26 deleting
destructors (the 13 menu controls, CGameInfoTorpedo, sUnitContact; ??_G and ??_E) free through VS2022's sized
global delete instead of a class operator delete: the CRT stub calls `::operator delete` (input.cpp's copy), which
calls Kernel!EngFree, the same function on the same pointer; (3) the 15 creators' CreateObject pass `__FILE__`
instead of the literal "../MessageNet/IMessageNet.h" to EngAlloc, which ignores file and line (Object.cpp).
Left for later: MISCONTACTS_OOL (an out-of-class definition with its FUNCTION line; C5); the header opt-ins not in
2.1.1, for C3: MSGNET_CREATOR_GETCREATOR_FIRST (it reorders TObjectCreator's virtual functions per TU, so the
vftable layout differs between TUs: one layout must be chosen with check_dll), INOUTCMD_CLASS_NAME_ARG (8 TUs),
NETSTREAM_NOINLINE (PageBarracks). Found: sh3.exe carries 48 absolute `__FILE__` paths of the build folder
(EngAlloc arguments, before and after C2); no behaviour, but the build folder leaks into the image (C3: a
relative `__FILE__`, e.g. /d1trimfile, V1 shows only string contents).
**C2 done** apart from V3 (one run for the batch, section 1).

**C3 report (2026-12-08).** *Property-table offsets*: `src/tests/cleanup/prop_offsets.py` rewrites a
literal offset as `offsetof(T, member)` with an `ENG_ASSERT_OFFSET(T, member, value)` after the function, where T and
the member are certain: T from the runtime class (`TClass::TClass`, `TRuntime<T, ..>::RuntimeClass`,
`T::Base::RuntimeClass`, an `XBase` typedef, `CRuntimeX` / `sRuntimeX` -> `CX` / `sX`, or the one class it
instantiates), the member from cl's own layout of T (/d1reportSingleClassLayout with the TU's command line), only a
member that starts exactly at the offset and is named once. 306 of the 655 literals in 87 TUs; the other 349 stay
literal: 269 are relative to a list / array element or a sub-object (no named element type yet: C4 / C5, when the
classes get real members), 26 fall inside a member (an array or struct), 30 have an owner cl does not know by the
guessed name, 24 an owner not found (custom props such as SoundInfoProp, the camera Cfg templates). A dry run of the
tool lists them. Checks: V1 PASS on all 28 images; every changed TU compiles with VC7.1 (section 5). V1 tool: an
EngAlloc address spilled to a frame slot and called through it is now followed for the line mask.
`/OPT:WIN98`, the implibdata import libraries and the PCHs are already left out of the VS2022 build by
vs/gen_projects.py (like the Placeholders): they go with the VC7.1 recipes (C10) unless a source-level part remains.
*The 14 byte-matching defines*, one commit each (V1 and compare_image on all 28 images, VC7.1 compile of the changed
TUs): V1 PASS for TRUNTIME_ACCEPT_EXPR, MSGNET_INLINE_IBASEOBJECT_DTOR, MSGNET_INLINE_ISAVELOAD_DTOR,
KERNEL_PLAIN_SMATERIAL_CTOR, SH3_COMMAIN_OB2 (with PageComMain's dead /Ob1 fallback) and KERNEL_DEFER_OPERATORS (the
clients' own operator copies, forward declarations and late EngOperators.h includes removed: Kernel.h gives every
client the one set). Changed code, all with the same calls in the same order (src/tests/cleanup/call_seq.py) unless
said: TRUNTIME_CFG_ALL_FIRST (one CameraManager CreateInstance, two independent stores swapped); TRUNTIME_PLAIN_NEW
(40 Clone/CreateInstance lose the EH state, the C2 category); MSGNET_INLINE_SIDNET_EQ (CPageGame::Refresh calls the
same import through a register); KERNEL_INLINE_AUTOPOINTER_COPY (CCameraManager's copy constructor, registers);
KERNEL_CTL_DTOR_SPEC (six TConfiguratorCtl deleting destructors, registers and import caching);
PROPERTY_NOINLINE_GROUP_CTORS and _CSTRPROP_CTOR (56 functions, registers and import caching, plus 4 constructor
unwind maps); KERNEL_IMPLICIT_SCONTROLLER_DTOR (46 SH3Sim destructors: 38 call Kernel's ~sController where the
implicit inline one called ~sRefTarget; the export is one jmp to ~sRefTarget). *Header opt-ins*:
MSGNET_CREATOR_GETCREATOR_FIRST changed emission order only (GetCreator is TObjectCreator's only new virtual, so its
slot follows the base's in every TU: sh3.exe's 23 TObjectCreator vftables are equal; V1 PASS); INOUTCMD_CLASS_NAME_ARG
(every global passed its class token, the default name: V1 PASS); NETSTREAM_NOINLINE (the default noinline helpers
everywhere: PageBarracks' CPageNetObject::Serialize now calls ReadInt / WriteByte / ReadByte, 12 each, where VS2022
had inlined them, and SerializeFloat is inlined into it; its floats only pass through movss, float_ops 0 -> 0).
*Absolute paths*: /d1trimfile makes __FILE__ relative to the repository and /PDBALTPATH:%_PDB% leaves only the PDB
name in the debug directory (vs/props/sh3.common.props): no build-folder string in any image (253 __FILE__ strings
and 28 PDB paths before); V1 --file-neutral PASS. Stale mentions of the removed defines are gone from comments and
build.json texts; ENGINE_HEADERS.md has a note on top (its dated sections are the record of the VC7.1 work);
re/tools' VC7.1 search scripts still name KERNEL_DEFER_OPERATORS. *Tools*: call_seq.py (the call targets of every
function V1 reports, cached imports followed per register); V1: a register holding EngAlloc's address followed along
forward jumps, relative branches tokenised by their offset in the function (a callee laid out right behind its caller
showed as a changed caller), the ??_U sink (operator new[](size, file, line): the character class matched only ??2),
operand-sized constants in relocated images, --file-neutral. Baseline advanced after each code-changing step
(build/cleanup_base/BASE_COMMIT.txt). re/tests: 268 passed, the same 31 failures as after C1 (test_c2frame /
test_c2sched cannot import here: re/experiments/c2probe is local to the main checkout). Accepted by the user (2026-12-08): the ~sController call of KERNEL_IMPLICIT_SCONTROLLER_DTOR and the
changed inlining of NETSTREAM_NOINLINE. **C3 done** apart from V3 (the after-C3 milestone).

**C4 report (2026-12-08).** *Tools*: `src/tests/cleanup/own_members.py` turns an offset-macro use on a class
into its member: the members from cl's layout of the class in the TU (base classes, the TU's own `#if` branch),
followed into members of class type (`m_41C.m_f8`, `m_Planes[1].m_f20[0]`), types from the declarations (also
`float *m_p14, *m_p18;`; an inherited member only from a base class cl names). A use becomes the member of the same
type at that offset, an array element (also `0xB + i * K`), or a new member split out of a `_pad` array of the
class (aligned, with `ENG_ASSERT_OFFSET`); anything else stays and is listed. Options: --upcast (a `MenuItem*` use of
a slot declared with a derived control type), --scope, --prefix (`CareerB()->`), --also, --include,
--member-fmt / --pad-fmt. `src/tests/cleanup/literal_sizes.py` (below). V1 per step, compare_image on all 28 images,
VC7.1 compile of the changed TUs and of the headers' includers.
*Done*: PB_AT 338 of 433 (305 constant, 33 indexed; 20 new members); PB_CAREER 24 of 33 (CGameInfo in
GameShared.h: m_1d9930 / 34 / 38, m_1feab8, the byte array m_1da43c); Kernel FLD 22 (sCamera, sGeometry; sGeometry's
`_pad_0xa7` is `unsigned char _unk_0xa7`, also for FastParticleGenerator); CAMF (36) and CAM_E8 removed: sCamera's
+0xB4..+0xC0 and +0xE8..+0x104 are declared for clients too, as cEngAnswer's `clones` (+0x201C); TEX_KIND /
TEX_ACTIVE / TEX_ENABLED removed (t->dataFormat, Tex.active[i], Tex.voidTex), one MATF; SUB_F 52 of 92 (nested
members of unit_Submarine); the own-class raw reads `(char *)this + N`, 21 of 22 (PageBarracks' text buffers;
the PB_AT step had declared +0x3a0 / +0x1170 / +0x11a2 / +0x11d4 as chars: they are char arrays now; sCamera
in OTLENG_dx.CPP); literal sizes: 43 of 122 sites become `sizeof(destination)`.
*Literal sizes*: only a destination `&x` or an array (proved per TU by a probe compile with a template that takes
only arrays: a pointer destination such as `memcpy(p, g, 4)` would give sizeof(p) = 4 here and 8 on x64). 105 were
changed, 61 put back where V1 showed a changed function (range clears over several members such as
`memset(&q.p[0].su, 0, 24)`, `strncpy(d, s, 0xff)` into a 0x100 buffer, Kernel's sGeometry / sMaterial clears),
and CPPatrolGrid's `memcpy(gridName, g, 4)` into char[5] (code-identical only because gridName[4] = 0 follows).
No assert per site, unlike this plan's table: V1 shows every kept site code-identical, and one compile per TU with
each `sizeof(x)` replaced by `sizeof(char[sizeof(x) == LIT ? 1 : -1]) * sizeof(x)` proves sizeof(x) equal to the old
literal at all 43, also where V1 sees no code.
*Changed code*: one function. PB_AT: CPageBarracks::SaveScrollOrigin, twice the byte store to m_314 and the vtable
load from this+0 swapped (independent addresses, same instructions, calls and float operations): **a new kind of
change for the user to accept** (instruction order of independent memory accesses). Baseline advanced after it; every
later C4 step is V1 PASS (no function changed).
*Tried and put back* (LTCG chose other registers / operand order): any member name in unit_Submarine::vf42
(the addss of `m_vF[2] = *(float *)&m_n328 + m_vF[2]` swaps its operands: equal results but for which of two NaNs
is kept); sCamera::SetParameters' Quat components and `&planes[i].x`. They keep their macros.
*Left, needing a decision* (the macro reads another type than the FITTED declaration at that offset; the declared
types are there for the copies' code): SUB_D 44 / SUB_B 7 / SUB_P 5 (doubles over SSub358's / SSub398's float
pairs, floats over int m_n10 / m_n414 / m_n418, bools over m_f10); TUBE_F 45 / TUBE_B 12 / BANK_F 12 (STorpTube and
STorpBank are int arrays: the original compares the launch progress as an int, `== 0x3F800000`, serialises the
floats with the int helpers and stores a tube pointer in an int); MATF in sMaterial's `int _unk_0x3c[5]` and
`unsigned _unk_0x60[4][2]` (the exported implicit operator= copies them as dwords; typed float members could make
it movss); FLD on sMaterial / sObject (an sObject function reading a derived class's fields) and type-mismatched
sCamera / sGeometry offsets; PB_AT 95 (two pointer types other than MenuItem* at one slot, float / int at one offset,
reads inside a member of another type, offset expressions), PB_CAREER 9 (SCrewNameTable and Quat members not
declared), gameinfo_decls.h's Log() (CLogbook incomplete there: C5). Retyping those structs is possible but moves
the casts to the int compares / copies and needs V1 per function; the macros carry comments that name the fields.
re/tests: 268 passed, the same 31 failures. Decided by the user (2026-12-08): **accepted** as a kind of change, two
memory accesses reordered when they have the same base and disjoint offsets and nothing else changes
(SaveScrollOrigin's); literal sizes **without a per-site assert**: `literal_sizes.py --verify` compiles every site
done (src/tests/cleanup/literal_sizes_sites.json) with a check that sizeof(x) is still the old literal, to be run
again before the x64 build; the reads of another type than the declaration **stay** until 3b (the pointer-in-int
ones are x64 blockers, section 6 item 13); vf42 and SetParameters **keep** their macros (a NaN-only difference is
not accepted); **V3 for C4 with the after-C5 milestone**. **C4 done.**

**C5 report (in progress, 2026-12-08).** Tools: `src/tests/cleanup/class_dups.py` (the classes defined in more
than one file the sh3 TUs include, from the tlogs; one-line definitions too: 193 classes, 569 definitions;
`--class X` lists the copies, `--layouts` compares cl's layouts), `unify_class.py HEADER CLASS...` (replaces the
copies by an `#include` of the header), and `v1_compare.py` now pairs a function whose signature alone changed
(a parameter retyped from a view to the real class) with its old name: listed as `renamed`, compared as usual.
Done, each V1-identical on the 28 images, compare_image 0 failures, VC7.1 compile of every includer:

| step | header | copies removed | names fixed on the way |
|---|---|---|---|
| CTDC, CTargetPtr | Mission/TDC.h | 14 + 3 | m_fParams[13] union, m_fRunTime[2] (was m_f8c / m_f90) |
| CSubTargeting | Mission/SubTargeting.h | 14 | +0x1c m_fSounding (m_n1c; Dials' "m_gunRange"); SubCmd's / SoundCmd's / GunSight's names |
| CRadioReports | Menu/RadioReports.h | 11 | (no data) |
| ContactSample | Mission/MisContacts.h | (names first) | m_hour / m_minute (were reporter ids: the owner is the game time), m_fHeading / m_fSpeed (MIS-74) |
| SPlatformInfo::m_pPlatform | Mission/PlatformsInfo.h | the SPlatformData view | SimData's CPlatform (m_szClassName, m_szFile) |

**Found: C5 has to go from the leaves inward.** A copy can only go when the class it is replaced by can be
included where the copy was, and the big hubs (sUnitContact 12, CContactsManager 12) sit on top of other
duplicated classes. The MisContacts.cpp / MisTargeting.cpp pair (one TU split in two) carries ~150 lines of the
same local views twice (CGameSim, CContactSettings, CMisSelection, CGunTargeting, CWeaponStations, SOwner,
SContactObject, SSimIDTable, ...); the sUnitContact views of NavMap / RadioReports / MapTools / MisSelection /
sh3commands read the same members under other names and types (+0x114 as `CDiveParams **` / `sDepthInfo **` /
`SDisplayInfoV *`: really SPlatformInfo, whose CPlatform is the player's CSubmarine; their +0x80 is
`m_fSurfaceDepth`); MisSelection's SelObject, MisTargeting's SContactObject and MisContacts' SContactNode2 are all
Kernel's sObject (`m_pos` +0x90 = `world.t`, `m_pNode2` +0x2c = `parent`, `m_pRoot` +0x20 = `subObjects`). Order:
(1) the Kernel / SimData views (sObject, sRefTarget members, CPlatform and its subclasses); (2) the mid-level
Mission classes (CGunTargeting, CWeaponStations, CContactSettings, CMisSelection, CGameSim, SContactUnit /
SContactUnitData = CUnit); (3) the hubs (sUnitContact, CContactsManager, then the rest by count). A first try at
sUnitContact (the 9 views replaced, MisSelection's view unified) stopped on (1) / (2) and was undone; the
findings above are what it needs.

**Step 1 (Kernel / SimData views) done**, every commit V1-identical, compare_image 0 failures, VC7.1 OK:
sObject for MisSelection's SelObject, MisContacts' SContactNode / SContactNode2, the picking code's SCamera /
SPickObject / SPickGeom (sCamera, sGeometry's bbox), UnitUtils' SObj2c / SObjXf / SObjRef, PageGame's player-name
views, PeriscopeView's SKeysObjV, MisUnitsConfig.h's unit-object views (parent / RemoveChild); SPlayerBoatCtl
derives from sController; cEngAnswer's client view names world / root (+0x223c / +0x2240: NavMap's CEngSceneV,
MisContacts' CRenderer, scene.cpp's casts); SimData.h's CSimData / CPlatform / CEquipment / CSensorCfg /
CEarthCoords for SSimData, SPlatformLists, SPlatformSkin, SNamedCfg, SSimDataView / SSimDataIDs (m_pIDManager),
SUnitPos. Kept, with the reason at the definition: Sensors' SUnitNode / SGeomBox (the nested world.t[k] /
bboxMax[k] members flip a commutative mulss in CSensorsCtl::Detect under LTCG) and MisUnits' SObjectActionInt
(sObject::Action declared float stores its 0.0f argument by another sequence). Open: CrewAI's SCrewObj reads
sObject +0xa0, still `_unk_0xa0` in both Kernel.h views (the camera behaviours link onto it: an attached
controller chain; naming it touches Kernel.dll's view); PageBarracks' SBkDamageRec (+0xa4 / +0xa8, past them a
subclass); UnitUtils' SUnitPos (a controller view); SFlotillaSkin (SimData.h has no class for the cargo entries);
the SRefNode / SCompNode / SUnitNodeG list nodes (SH3Collisions' TListNode<T>, not Kernel: with the controller
step). Copies of the game's own classes (CGameSim in GameShared.h, the SH3Sim controller views) are step 2 / 3.

**Step 2 (mid-level Mission classes) done as far as it goes before the hubs**, every commit V1-identical,
compare_image 0 failures, VC7.1 OK on every transitive includer:
- **CGameSim**: moved with CSceneLoader, SFogParams and SSceneStats from game/scene.h to game/GameSim.h (only
  Kernel and WaterObject.h by value, the rest declared), so Mission can include it; `m_7e8` is
  `CSimData *m_simData`; scene_decls.h's CTimer view is SH3/Timer.h. The copies of MisUnitsConfig.h, MisContacts,
  MisTargeting, MisSelection.h, MisConsole, Sensors and Menu.cpp go (members: m_mission, m_simData,
  m_idManager, m_loader (MisSelection's CSimWorld and MisContacts' CRenderer: its root sector), m_terrain->m_tiles
  (TerUtils.h), m_units, m_time; SSimState was CTimer: SetFlags / m_nFlags = Update / m_running, the mission's
  0x1000 / 0x2000 flags are timer channels 12 / 13).
- **CMisSelection**: one class in MisSelection.h, which includes MisContacts.h instead of its sUnitContact /
  SelHolder / SelTarget / CContactsManager views (SelHolder = SContactHolder; m_114 / m_118 = m_pInfo /
  m_pDisplayInfo) and declares the selection's globals once. Its view is Mission/PlayerBoatCtl.h's SPlayerBoatCtl
  (sController-derived; MisContacts' SContactView and SPlayerBoatCtl were the same controller 0x2e7a6593).
- **CGunTargeting** (Mission/GunTargeting.h, 7 copies), **CWeaponStations** (Mission/WeaponStations.h, 5 copies
  plus PagesG_ext.h's CSubTargeting), **CContactSettings** (Mission/ContactSettings.h, 6 copies, 7 externs).
  Names fixed: CGunTargeting +0x2c `m_fHydrophoneVolume` (was m_fRateScale: the definer only sets it, SoundCmd
  keeps it in 0.8..1.0 as SNDMSG_HYDROPHONE_VOLUME, Dials shows it); its contact is sUnitContact (SRadioContact's
  'm_fSpeed' / 'm_fRange' are the newest sample's m_fHeading / m_fSpeed).
- Found: SH3 Game.cpp stores menu font 15 into CWeaponStations +0x24 (`m_n24`), which Update passes to the
  turret as SetMode(m_n24) (1.4b behaviour; written as an explicit cast, nothing changed).

Left for step 3, because they need a hub first: GameShared.h's CGameSim (its m_career is SH3's CCareer, a copy
of CGameInfo: 662 uses), Menu's CAIOfficersSettings (CCrewAI's task fields) and CGameInfo views, and
SContactUnit / SContactUnitData. The latter are not one class: SContactUnitData is CUnit (its 'm_fSpeed' +0x78 is
m_fHeading), but SContactUnit stands for a CUnit (0x20001000; its m_pController +0x04 is CTypeID::m_lTypeID,
which sh3 uses as a per-object pointer: the unit's controller, a trigger's zone / objective), a radio report
(0x20001001; +0x0c / +0x2c lie inside CUnit's coordinates) and a group (+0x34 CUnitGroup::m_pLeader). It goes
with sUnitContact: m_pUnit typed CTypeID*, each site cast by its type id.

**Step 3 (the hubs), in progress.** First, with the user's OK, `../../../lib/include` (and `../MessageNet/` for
sh3commands) on the include path of SH3 and sh3commands (their build.json; lib/include holds only TVector.h), so
their TUs can include the Mission headers. Then, V1-identical per commit:
- **SContactUnit / SContactUnitData** go: sUnitContact::m_pUnit is the SimData object as its base `CTypeID*`
  (CUnit 0x20001000, CUnitGroup 0x20001001, CRandomUnitGroupInst 0x20001102); CContactsManager's methods take
  CTypeID*. (A local for `((CUnit*)unit)->m_pGroup` in UpdateContact saved reloads: 7 instructions fewer, so the
  expression is repeated as the original did.)
- **sUnitContact**: 11 definitions -> 1. The copies' fields, found on the way: +0x114 -> +0x80 / +0x70 is the own
  boat's CSubmarine::m_fSurfaceDepth / m_fPeriscopeDepth (SPlatformInfo::m_pPlatform); SubCmd's 'maxDepth' +0x84
  is m_fTorpLaunchMaxDepth, its 'diveDepth' m_fMaxDepth, its speed table m_afEngine; the holder +0xf8 is
  game/scene.h's CUnitInstance (+0x28 the CUnit, +0x2c the SelTarget; SContactHolder stays as its view for now);
  +0x128 is m_bShowSensors (the map's flag; the save stream reuses it for the own contact; was m_bLocal).
- Found: CGunTargeting +0x1c (m_pReportContact) is the contact RadioReports' FormatContactReport reports
  (vanilla 0x491d1e): the sonar man's target, set by CrewAI's CSpeedTask::Execute (vanilla 0x4c3ceb; first
  noted here as never set, wrong: the write went through CrewAI's SCrewTargetSlot view). gameinfo's UpdateEnemyContacts counts removed contacts (m_bRemoved set), the other
  loops the ones not removed (comments only).
- **CContactsManager**: 11 -> 1. GetContact / CycleTarget
  are CSubTargeting members (MisTargeting.cpp, no member use; CameraCmd calls them on g_pSubWeapon);
  v1_compare.py's `--pair OLD NEW` compares a member moved to another class.

- **The MisFight family** (MisFight.cpp / CrewAI.cpp / ContactSettings.cpp, the same code three times, C7's
  in-TU copies): its ten sUnitContact views go, MisFight.h includes MisContacts.h, SubTargeting.h and
  GunTargeting.h in place of its copies; GunTargets.h's gun targets are sUnitContact* (MisSelection,
  PageBinocular), Sensors.cpp's SContactView goes. v1_compare.py's `--pair` also takes a global whose decorated
  name changed with its type. sh3: 149 classes in more than one file (162 before).

- **CSubTargeting**: PageGame's copy goes (the others were forward declarations), so 1 definition; g_pSubWeapon is
  declared once, in SubTargeting.h (17 separate externs before). sh3: 148 classes in more than one file.

- **CGameInfo**, first part: the small copies go (Menu, UnitUtils, sh3commands' three decls; MisCmd's CGame /
  CGameInterface / 'CCareer' views become gameinfo_decls.h's CGame -> CGameSimView); CLogbook / CLogText 1
  definition (Mission/Logging.h; +0x08 m_nCursor). Found: CGameInfo +0x1fea5c is the silent-running flag
  (m_bSilentRunning; SubCmd_decls.h had m_bMultiplayerMaster, SubCmd's own copy m_bMaster). Left: GameShared.h's
  CGameInfo, the big page view. It cannot include gameinfo.h until (a) the 11 other types both define agree
  (SPatrol, SCareer, SEquipCfg, SAmmoType, SCompartmentCfg, SCrewRec, SFlotillaSub, SCareerFlotilla, SSubAmmoCfg,
  CDummySlot, CMsgList) and (b) gameinfo_decls.h's own views of the game (CGame, CGameSimView, CLogbookHolder =
  CMisUnitsConfig) give way to SH3/Game.h's CGame and game/scene.h's CGameSim: the CGame / CGameSim hub comes first.

- **CGame / CGameSim hub**, CGameSim part: GameShared.h's CGameSim view (with its CMissionState view of +0x7ec)
  and gameinfo_decls.h's CGameSimView go; the SH3 pages, Menu, gameinfo and sh3commands use game/GameSim.h
  (m_career -> m_gameInfo, m_7ec -> m_units, m_7f8 -> m_player, m_7e4 -> m_mission, m_7e8 -> m_simData,
  m_79c -> m_terrain, m_824 / m_828 -> m_seconds / m_hours, m_904 -> m_postEffect, m_20 -> subObjects, m_time a
  SYSTEMTIME; GameSim's +0x948 is the string lookup m_getString, +0x940 m_bRestartRequested). CGameInfo's
  signatures take CGameSim*. gameinfo reads the real CMisUnitsConfig (m_b30..32, m_nCampaignDay, m_log3,
  m_destroyed; its CLogbookHolder / SSunkUnit / CUnitsConfigCalls views go), CMission::m_objectives (SExamHolder:
  CObjective m_nState / m_nRenown), CSimData (SSimDataView) and SH3/Pages/NetStream.h's CNetStream (its own copy
  goes). Found (names only, from the binary and the callers): sim +0x80c is the Sun object (0x4d6e52 finds the
  light "Sun" and gives it the CSunHalo), so 0x473850 'IsPeriscopeRaised' is **IsSunUp** (the periscope compass
  is dark by day, green at night); sim +0x3d0 is m_water.m_sea.m_windSpeed (the barracks' bad weather);
  CDestroyedUnit +0x18 is an EUnitType and +0x1c the unit's **side** (MisUnits passes unit->m_nSide; gameinfo
  indexes [RENOWN] NEUTRAL/ALLIED/AXIS with it), not 'merchant / warship / other'. Left as views for later hubs:
  CPlayerUnit (the player's unit object, gameinfo's PlayerUnit(sim)), SoundSM's CLogbookView and Game.cpp's /
  PageSaveInGame's one-member CMisUnitsConfig views (CMisUnitsConfig: 5 definitions; Mission/MisUnitsConfig.h does
  not yet fit the SH3 TUs: SFlotilla, GetMultiplayerMaster). V1: one function differs,
  CGameInfo::UpdateRenownInPatrol (VS2022 register / stack-slot allocation only: one more local, the address
  arithmetic of m_patrols[career][patrol].m_sunkShips[n] in another order; the same memory reads and writes).
  Five builds with the old view shapes inside the function bring it back to 730 instructions but still move one
  slot, so the CGameSim switch itself causes it: **accepted by the user (2026-12-09)**. sh3: 144 classes in more
  than one file.

- **CGame / CGameSim hub**, CGame part: gameinfo_decls.h's and SoundCmd_decls.h's CGame views give way to
  SH3/Game.h. CGame::m_100 (object 0x67000000) is CPageBarracks* m_barracks (its CGame100 stand-in goes).
  Through Game.h: sh3commands' three CMenuStrings copies -> Menubase/menuruntime.h; Mission/MisUnitsConfig.h's
  SMultiplayer view and GetMultiplayerMaster copy -> SH3/MPMaster.h (the same calls). ../Menubase/ is on the
  include path of sh3commands, Mission and game now (build.json and sh3.vcxproj's per-file lists), as on SH3's
  (menucontrols.h is found through /I for its __FILE__); no Menubase header shadows one of theirs. Left: MenuCmd's
  CGame view. Game.h there brings SH3/_pending_game_decls.h's SH3Commands view (against the real
  sh3commands/SH3Commands.h) and the SH3 page headers GameShared.h's CGameInfo (against gameinfo.h): it goes
  after the SH3Commands and GameShared.h CGameInfo hubs. Until then its views carry the real names (m_children,
  m_sim -> m_gameInfo -> m_bSilentRunning, m_barracks -> m_3f8). Found (names only, sh3.exe 0x50fc1c): the view's
  "Close" (slot 24, +0x60) is MenuItem::Refresh; CPageEventCamera +0x125 is m_bMainView (the event is shown in the
  main view: the camera's post effect, no inset; MenuCmd's "activate event cam" sets it), and +0x126 m_active (the
  camera is showing an event) is what MenuCmd's view called m_enabled. Sim/Sim.h's CGameSim is SH3Sim.dll's
  stand-in, not an sh3.exe copy (it stays with the DLL). sh3: 144 classes in more than one file.

- **CGameInfo**, second part: SH3/GameShared.h's page view goes. It includes game/gameinfo.h now (CGameInfo and its
  types, gameinfo_decls.h's SCrewRec / SSubAmmoCfg / CDummySlot, CGameSim) and keeps only `typedef CGameInfo CCareer`,
  GetPlayerContactPlatform and the CH / RA dummy-slot tables. The 13 shared types take one definition each (SPatrol,
  SCareer, SCareerFlotilla, SFlotilla = SFlotillaCfg, SFlotillaSub, SAmmoType, SEquipCat = SGunCfg, SEquipCfg,
  SCompartmentCfg, CCrewModelNames = SHeadSet, SCrewRec, SSubAmmoCfg, CDummySlot, CMsgList); the page uses take the
  loader's names (the cfg keys, the data/Crew folders), and where the view's name was the better one gameinfo.h takes
  it (SPatrol m_subType / m_subVersion / m_subName / m_patrolArea / m_flotilla / m_desc / m_nSaves; SCareer
  m_experience / m_medals; SCrewRec m_healthStatus; CGameInfo m_subType / m_subVersion / m_1da37c, m_lineColors[3]).
  Found (names and types only, same code): +0x30..+0xa4 are floats (gameinfo's Serialize already wrote them as
  floats): m_compState[12] (efficiency per compartment), m_radioSkill[3], m_sonarSkill[2], m_compSkill[12]; +0x1fea60
  is a float; SCrewRec +0x6c is m_qual[3], m_special, m_medalIdx[9] (the view's list[13]), +0xd1 m_medal[9] and +0xda
  m_qualFlag[9] (the view's quals / m_da); the view's crew model tables are SHeadSet + 0x54 (bodies = helmet, uniforms
  = headphones + the two caskets, ...); the engine / hull factors are m_equip[0 / 1].m_value indexed by the upgrade's
  string id - 0x4ec / 0x4ef; the flotilla names table is m_months[year][month - 1]. Accepted V1 difference (user,
  2026-12-09): Serialize reads the two sonar skills through their float member; an int view (`(float *)&m_6c`) kept it
  identical, the float lvalue swaps base and index of one store in the string read that follows (`mov byte
  [edi+esi], 0` for `[esi+edi]`, the same address). The automated renames went through the compiler's
  C2039 positions (#line-aware); members that kept a name at another offset (m_guns, m_equip) were renamed first so
  every use was flagged. Local copies replaced on the way: PageUboat's SSubmarineCfg / CUboatTypes view,
  PageRecognitionManual's CMisSelection, and the CMenuStrings copies of RadioReports, CPHsieCore and CPHsieCrew.
  sh3: 131 classes in more than one file.

- **SH3Commands**: the ten copies (SH3/_pending_game_decls.h, Menu's Menu / MapTools / NavMap / UnitPicker /
  Gui/Dials.h, Mission's ContactSettings / CrewAI / MisFight / UnitUtils, CPHsieCrew) give way to
  sh3commands/SH3Commands.h. Found: SH3Commands is a controller of the simulation (CGame attaches m_sim with
  Assign), so s_pSH3Commands->target is the CGameSim. Mission's game UI views (SGameUIView +0x2c -> SGameView,
  SGameUI +0x2c -> SMessageBox +0x83c) are sController::target -> CGameSim (m_player +0x7f8, m_gameInfo +0x83c);
  0x4b8480 GetGameMessageBox is GetCommandsSim. SH3/Game.h's IGamePanel view goes: CGame::m_panel is
  SH3Commands*, its Show / Hide / Attach / m_visible are sController's Reset / Stop / Assign / running, and
  PageGame's slot-14 Query is FindCmdHandler.

- **MenuCmd's game views**: MenuCmd_decls.h includes SH3/Game.h (CGame; menubase's MenuPage and CMenuInput come
  with it), PageEventCamera.h (CEventCamPage = CPageEventCamera), game/gameinfo.h and PageBarracks.h; CameraCmd's
  GAME_REMOTE_CAM (+0xd4) is CGame::m_multiplayer. CGame::m_children is a MenuItem*, whose virtual FindByID hides
  the sRuntimeInstance one that MenuCmd::Reset calls: the call casts to sRuntimeInstance. Two views stay until their
  classes get headers: CRecognitionManual (PageRecognitionManual.cpp) and CMenu (Menu/Menu.cpp).

- **CMenuStrings**: the last copies (MapTools, NavMap, CPHsieRadio) include menubase/menuruntime.h. NavMap's other
  menuruntime views go with it (CMenuInput, CMenuFontList, g_MenuFocus_p3, and SetVec3, identical to menubase.h's);
  its MenuFont view becomes menucontrols.h's MenuFontMetrics (the font's text painter, slot 2). The font class itself
  stays a hub of its own: menuruntime.h's MenuFont has no DrawText, and menucontrols.h (MenuFontMetrics) and
  PagesF_ext.h (CFontBase) view it with it. sh3: 122 classes in more than one file.

- **The font class**: menuruntime.h's MenuFont was a view of font.cpp's CFont (game/font.h; the (char*) ctor, size
  0x13a4, m_material +0x390): menuruntime.h includes game/font.h and every sh3.exe view goes (MenuFont,
  menucontrols.h's MenuFontMetrics, MenuFontMO, CSightFont, CChatFont, the CFontBase copies of MenuMovie,
  PageNetSync_ext.h and PagesF_ext.h). Members: DrawText = Render (slot 2), m_height = m_maxHeight, m_charWidth =
  m_spacing. Found: Render's flags are an unsigned short (every caller's view had it; font.h said unsigned int; with
  the short, Render itself compiles the same and the callers match). The VS2022-only wrapper
  MenuFontMetrics::GetTextWidth goes (in the VC7.1 build its name was an alias of CFontBase::GetTextWidth 0x50ec20;
  the recipe's alias entry goes with it): V1 shows the callers' call target renamed (and one EH thunk 16 bytes
  further on), no other change. DrawLib's IFontDraw / font::CFont and SH3Controllers' IRadarFont are other images'
  interfaces and stay. src/tests/menubase's stubs follow. sh3: 121 classes in more than one file.

- **CMisUnitsConfig**: the six views (game/scene_decls.h, MisEvTrigObj.h, MisFight.h, PageGame.cpp, PagesI_ext.h,
  PageSaveInGame.cpp) give way to Mission/MisUnitsConfig.h. Its private views (random groups, rosters, the guns'
  SGunCtl, targeting) move to Mission/MisUnits_views.h, which the TUs that had them include in its place (same
  line, same tokens): MisFight's own SGunCtl is another class of the same name. The methods only MisEvTrigObj.h
  declared join the class (CheckZoneTrigger, DoMessageEvent, DoObjectiveEvent, CheckZoneObjective, CheckTimeTrigger,
  DoUnitEntryEvent, UpdateEventTriggers); the view names map to the real members (m_pTime = m_pEngine, the
  CMissionEngine; m_nEntryDate / Time = m_nDate / m_nTime; m_pPos = m_pPlayerUnit; m_bIsServer = m_bServer;
  m_nPlayerId = m_id). Found: +0x31 / +0x32 are m_bGridReached / m_bGridDone (gameinfo stores them as
  m_reachGridObjCompleted / m_patrolGridObjCompleted), +0x68 is float m_fTimeInGrid, +0x5c / +0x60 are float
  m_fEnemyOdds / m_fFriendlyOdds (MisFight); +0x2c18 is m_net (PageMuseum's ResetAlpha writes its four ints in the
  SNetSlots ctor's order). CUnitInstance::m_object is the mission unit: game/scene.h's m_unit is a CUnit*, and its
  dtor calls CMisUnitsConfig::OnUnitRemoved (slot 10) by name. The Stiebler null-grid hook takes the member's char**.
  The local CRadioReports and CLocationReachedMsg copies go. Accepted V1 difference (user, 2026-12-09): with the two
  floats, VS2022 no longer merges Reset's (and the inlined constructor's) twelve zero stores of +0x34..+0x63 into
  three movups; the same 48 zero bytes, and the addresses after them shift. CMissionMgr / CUnitRemover
  (MisEvTrigObj.h: the CGameSim seen by the event functions) stay for the CGameSim views. sh3: 119 classes in more
  than one file.

- **CGameSim views**: game/GameSim.h names +0x7fc/+0x800/+0x804 m_controlRoom / m_radioRoom / m_conningTower
  (LoadScene's <class>_CR / _RR / _CT). Replaced by CGameSim: SubCmd's Game (loader root, terrain height cache
  CTerrainTiles::GetHeight, m_player, m_7f0, m_gameInfo), CameraCmd's PU_* macros and IsViewLocked's offsets
  (CGameInfo::m_1da484), MisEvTrigObj's CMissionMgr / CUnitRemover (DoMessageEvent / DoObjectiveEvent /
  DoUnitEntryEvent take the CGameSim*; RemoveUnit is CMisUnitsConfig::ResetUnitObject; the unused CTimeKeeper
  goes), the Mission SSimView / SSimRoot / SStrikeSim / SUnitsConfigView views (CCrewAI::m_pSim is a CGameSim*,
  the gun accuracies are CGameInfo::m_compSkill[9] / [10]), PageMuseum's CMuseumSim (CMission::m_units, the roster's
  countries, CSimData::m_platforms, CUnit::m_bSpawned / m_nCommander), SaveMsgs' CGameSimS (m_hours / m_seconds
  carried as the floats' bits, as the message's ints), NavMap's CSceneV (CMission units, CTerrain::m_locations,
  m_time), Game.cpp's CMisUnitsConfig and CRadioReports one-liners (the real ones, also one byte), and the
  CommunityPatches sim views (CPHsieCore, CPHsieRadio, CPStieblerCmd, CPStieblerSim, CPWolfpack). The Mission
  files' compartment damage node is SCompDamageNode (gameinfo_decls.h has its own SDamageNode). Kept for their own
  hubs: the CCrewAI views (scene_decls.h, SubCmd_decls.h; SaveMsgs / Menu.cpp CAIOfficersSettings) and the player
  object views. V1: no change. sh3: 112 classes in more than one file.

- **CCrewAI**: CGameSim +0x7f0 is m_crewAI, the real Mission/MisFight.h CCrewAI. scene_decls.h's view goes (scene.cpp
  includes MisFight.h; Update / Start are slots 4 / 5 there too), SubCmd's one-slot view goes (the order goes to
  CCrewAI::Dispatch, slot 9, with the SubCmd as its CCrewMsgHandler), and the CAIOfficersSettings views of Menu.cpp and
  SaveMsgs.cpp go: the gun orders are CGunCrewTask::m_deck / m_aa (SGunSettings), +0x100 CManGunsTask::m_nOrder (0x117:
  man the guns; the old comment said radar mode), +0x104 its m_fTimer, +0x110 CSpeedTask::m_nOrder, +0x10..+0x24 the
  CAttackTask, +0x34 CAlertTask::m_n0c. The save message carries the float members (the attack headings / time / depth,
  the man-guns timer) as their bits, as before. Left: CCrewMsgHandler (MisFight.h) is a one-method view of SubCmd.
  V1: no change. sh3: 110 classes in more than one file.

- **CGameInfoTorpedo**: the six views (CPStieblerCmd, Dials, NavMap, PeriscopePage, PeriscopeView, SubCmd_decls.h)
  include game/GameInfoSensor.h. The header no longer pulls in GameInfoSensor_decls.h (its sensor views clash with
  NavMap's): it includes Kernel.h and IMessageNet.h and declares CGameSim / CSensorsObj, on the same lines (the
  inline Clone / CreateInstance __LINE__s stay); GameInfoSensor.cpp includes the decls first. NavMap reads the
  torpedo's target as sController::target. V1: no change. sh3: 109 classes in more than one file.

- **MisFight views**: ContactSettings.cpp and CrewAI.cpp (split from MisFight.cpp) each carried a copy of MisFight.cpp's
  44 views (SCrewObj, SHelm, SDamageUnit, SAirStrikeOdds, STerrainRay, SGunCtl, ...; all three copies identical).
  They are in the new Mission/MisFight_views.h (MisFight.cpp's text and order, each with its comment), included where
  each file's first copy was (after every __LINE__ user). The file-scope helper functions (StopGun, CrewUnit,
  ContactTarget, ...) are still repeated in the three files. SGunCtl's copy in MisUnits_views.h stays for now.
  V1: no change. sh3: 68 classes in more than one file.

- **By count, first round** (V1: no change for any):
  - CTorpedo: the five views and the two STube views merged into Mission/Torpedo.h (an sRefTarget with the union of
    the slots and members; the getters / setters pair up).
  - CMapGrid: the class moved from MapGrid.cpp to Menu/MapGrid.h (MapGrid.cpp's #line raised by the class's lines).
  - CMessageFinder: one class, SH3/MessageFinder.h. The 3-argument ctor (0x44bf30, inline in PageGame.cpp) is
    declared in the class; its inline body follows under MESSAGEFINDER_INLINE_CTOR, which PagesF_ext.h defines (the
    pages where sh3.exe inlines it).
  - MisContacts.cpp / MisTargeting.cpp (split pair): their 9 shared views in Mission/MisContacts_views.h; its
    CCrewAIConfig is MisFight.h's. MisContacts.cpp uses __LINE__: a #line follows each removed block.
  - MenuCmd, CPageMessage: their headers. SSlotPos, g_crewSlotPos, CCrewQuota: SH3/CrewData.h (gameinfo.cpp includes
    it on its SSlotPos line; its CCrewRange copy is a comment now). CGameI: once, in SH3/Game.h.
  - CLoadingPage: Menu/PageLoading.h. CViewUnit, CUnitList, CUnitPicker: Menu/UnitPicker.h (the pages read the
    command name as m_cmd). Both moved out of their .cpp with a #line after each block.
  sh3: 48 classes in more than one file.

- **By count, the 3-copy classes and the pairs** (V1: no change, apart from symbol names noted):
  - CpHullView is gameinfo's SHullInfo; CSensorsObj / CSensorParams: Sensors/SensorsObj.h. CSubTypeList:
    Menu/SubTypeList.h. STerrainRay / STerrainProbe: Mission/TerrainRay.h; SUnitEntry and its object views:
    Mission/UnitEntry.h (CSubTargeting::m_pScene is the CTerrain; the shallow-water test reads its tiles).
  - Views of SimData classes replaced by them: SUnitDesc = CPlatform, SCountryView / SClassRosterView = CCountry /
    CClassRoster, CUnitPosZ = CUnit. SQuadPoint = Kernel's sPoint (scene.cpp reads the colour as a Quat through
    QUAD_COLOR; DrawMuseum's static is renamed in its decorated name only).
  - Merged into the real class: SAirStrikeOdds into CMisUnitsConfig (OnRadioMessageSent / OnContactReported: renamed
    symbols, same code); SGunCtl / SWeaponCtlView / SStationCtl / SWeaponMount into MisFight.h's CWeaponCtl (+0x48 is
    a union: read as a byte and as a dword); RadioReports' CDestroyedUnit (its +0x1c is the side).
  - New headers for classes that lived in a .cpp or were copied: Mission/TubeSystem.h, Mission/GameConsole.h,
    Menu/MapQuad.h, Menu/TerrainPal.h, SH3/Pages/ThickLine.h (not all of MenuUtils.h: its extra declarations reorder
    the VS2022 build's .bss of NavMap.obj), Menu/MapView.h (CMapView and the two views; pages call Recenter, slot 11),
    Menu/Periscope.h (full layouts), SH3/Pages/PageRecognitionManual.h, Menu/SaveMsgTemplates.h (included where the
    templates were: emission order), Sensors/SensorsCtl.h (the FITTED class operator delete only for the sensors
    TUs: SENSORSCTL_CLASS_DELETE), game/SubAmmoCfg.h, game/GameEventListener.h, sh3commands/InOutCmd/SMOwner.h,
    Menu/Menu.h. CPageLoadMenu joined Menu/PageLoading.h, SKillerCtl MisUnits_views.h, CCrewPool SH3/CrewData.h
    (g_CrewPools is twenty pools: the original's 552000 bytes up to g_PlayerName).
  - Real headers included in place of views: TerUtils.h (CTerrainTiles), MissionGenerator.h, CampaignRadioMessages.h,
    GuiDials.h, MapTools.h (PageNavigationMap; its class names the MsgNet types qualified), AI_SM_Actions.h.
    MenuMovie.h is lean (menucontrols.h, not PagesC_ext.h) and shared: CLogMessage, CMenuProgressBar,
    CMenuAnimScroll. MenuMoveController: menubase.h's definition serves menubase.cpp (its guard lines are comments).
  - Each class moved out of a .cpp that uses #line or __LINE__ leaves a #line giving the next line its number.
  sh3: 3 classes in more than one file, none a copy: Hsie and Stiebler are nested types of two different structs
  (CommunityPatchConfig's ini options, CommunityPatchState's runtime state); IMessenger is MessageNet's client view
  (IMessageNet.h) beside the DLL's own (IMessengerDll.h, MESSAGENET_EXPORTS only).

- **Helpers of the split MisFight files** (V1: no change): their eleven shared inline helpers moved into
  Mission/MisFight_inlines.h (AirStrikeFoldPin, Zero3, ClampET; included where AirStrikeFoldPin stood) and
  Mission/GunCrewHelpers.h (CrewUnit .. FastSqrt; where CrewUnit stood). Every caller follows its include, so VC7.1
  inlines the same calls. The dead SelectAttack / AimDeckGunAtTarget copies in MisFight.cpp and ContactSettings.cpp
  went (static __forceinline, never called there).

- **Inline helpers with one body everywhere** (V1: no change): 24 more, in 48 files. Each module's set moved into one
  header, which each file includes where its first live copy stood (a check refused any move past a call; the late
  definitions of font.cpp and the two particle generators keep their place): SimData/SimDataIni.h,
  SimData/RandomTimes.h, SH3Sim/SimInline.h (ten helpers), game/MathInline.h (SetVector, FtoU, RoundToUInt),
  Particles/ParticleMath.h, CommunityPatches/CPSimAccess.h, SH3/Pages/CrewSlotForQual.h, SH3/Pages/UnitRenown.h.
  Copies nobody called went (MisTargeting's GetRenderOrigin / InfoName, MisUnitsConfig's UnitRange / ZoneDistance,
  Locations' SetVector, AIFight's SimSub3 / SimMad3). #line only where a file uses #line or __LINE__.

- **Inline helpers that differed only in form** (V1: no change): of the 29 names whose bodies differed, the copies
  that were the same code (parameter names, hex case, static or not, __forceinline / inline, __cdecl, FastInvSqrt's
  in-place form) moved into Kernel/FastMath.h (FastSqrt, FastInvSqrt, FtoB, FastFloatToInt, Random01, RandomUnit; 18
  files), Kernel/Vec3Inline.h (the float[3] VecCopy / VecAdd / VecScale, VectorSub, TransformPoint), game/GameMath.h
  (VecCopy on pointers, SetPosition), Mission/AngleBetween.h, Multiplayer/MPSerialize.h, SH3Sim/SimClampXform.h
  (SimClamp1, SimXform; not SimMath.h: Sim/SimMath.h is found through that name) and EffectManagers/RandomInt.h;
  SimData's double Random01 joined SimData/RandomTimes.h. Locations.cpp's unused grid helpers and SetPosition went.
  What remains under one name is different functions (RandomRange x4, AngleDiff in degrees / radians, IsNilID, Sub,
  UnitDistance, Rand01 float / double, AddVec3, the VecSub / VecAdd / Dot / TransformPoint overloads); they stay.
  Only RandomInt has one signature with two bodies in linkable objects (MissionEngine divides by 2^32, the effect
  managers multiply by 2^-32): the same values, so it stays too.

Duplicate out-of-line bodies (done; V1: no change). `src/tests/cleanup/comdat_dups.py` lists the COMDAT functions
with different bodies in the objects of one image, and `comdat_triage.py` compares what each copy reaches (the
module's out-of-line functions expanded, vtables and constants ignored). On the VS2022 objects: 137 names (SimData
79, DrawLib 16, SH3Collisions 14, MessageNet 12, sh3 6, FileManager / Sound 4, Multiplayer 2), almost all
deleting destructors (??_G / ??_E / ??_F).
- Every name but one has a single source definition. Its copies differ only by compile context: a destructor or
  constructor inlined in one object and called in another, or a TU-level define (NETSTREAM_NOINLINE: CNetStream
  ::SerializeInt 25 vs 87 bytes; DRAWLIB_INLINE; MENU_NEW: MenuPage::CloneItem 53 vs 163 bytes). 133 are SAME by the
  triage. The 4 DIFF ones were checked by hand:
  - CHitListeners' destructors: ColisionableObject.obj inlines ColTrackHitListeners (the set erase),
    SH3ColManager.obj calls it; the triage does not expand an inlined body.
  - ??_FCTrigger: MissionObjects.obj inlines the CTrigger constructor, Equipment.obj calls it.
  - (The fourth is SimTime, below.)
- The exception: `SimTime()`, two inlines with different bodies (Sensors.cpp: &g_pSim->m_time; PageBarracks_ext.h:
  g_pGame->m_sim + 0x82c). They read the same field of the same object and are never called out of line (no
  copy in sh3.map). PageBarracks' one is GameSimTime() now, typed: &g_pGame->m_sim->m_time.
- The inventory's "SimData ??_E with a different StdAfx.obj copy" are of this kind: StdAfx.obj sees the destructors
  out of line; the same operator delete is reached.
- Left for C5 step 3: SUnitPos is not a Mission struct copy. It, SPlayerBoatCtl (Mission/PlayerBoatCtl.h), CrewAI's
  SCrewObj, MisFight_views.h's SCrewUnitView and SubCmd_decls.h's Submarine are views of SH3Sim's unit_Submarine
  (controller 0x2e7a6593, SH3Sim/Submarine.cpp on Sim/Hydro.h). Sim/Sim.h has SH3Sim's own stand-ins of sh3.exe
  classes (CGameSim, ...), so sharing its headers with sh3.exe is the SH3Sim part of the foreign-object step.

The foreign-object macros and raw reads (C5 step 3, in progress; the user's rule of 2026-12-10: codegen-only V1
differences, i.e. same reads, writes, calls and values with other registers or instructions, are accepted and
listed here and in the commit):
- EnvSim's ENV_AT on the game root (48 of 82): SEnvMgrNet.h includes game/GameSim.h (with <windows.h>, lean and
  NOMINMAX, for CGameSim::m_time's SYSTEMTIME; the first windows.h in SEnvMgr.cpp: V1 shows no other change) and
  reads CGameSim through EnvGameRoot(m_pRoot) (a plain cast, no base adjustment). The sea parameters are
  m_water.m_sea's (CSeaWaves; EnvSim's names in the comments of its wave table), the fog and water colours
  m_fogAbove / m_fogUnder / m_waterColor0/1 / m_waterAlpha0/1, the foam colours m_water.m_foam->m_dayColor /
  m_nightColor, the date m_time.wMonth / wDay, the rain intensity m_820. Kept by offset: the embedded wave
  surface +0x35C (called through the member, its virtual Init would bind directly to sh3.exe's CSeaWaves::Init).
  V1, accepted (codegen only): SEnvMgr::Init, the argument registers of FogTable::GetRange / GetEF and the copy of
  m_820 into the rain (movss for mov, the same bits).
- The lights: Kernel.h's client sLight takes the DLL view's names and types for +0xD8 / +0xDC / +0xE0
  (float intensity, int slot, bool dirty; was unsigned int _unk_0xd8 ...). SEnvMgr's m_pAmbientLight /
  m_pSunLight / m_pSunReflection are sLight*; its 11 light ENV_AT reads and EffectManagers' LightEffect.cpp
  (*(float *)&light->_unk_0xd8) use the members. V1: no change.
- The mission (EnvSim's EnvMissionInfo view of CGameSim::m_mission): SimData's CMission weather members take
  their ini keys' names (m_nFog / m_nFogRand / m_nClouds / m_nCloudsRand / m_nPrecipitation / m_nPrecipitationRand
  / m_nWindHeading / m_fWindSpeed / m_nWindRand / m_nWeatherInterval / m_bSeaType; were m_nWeather275c ...; 102
  uses in SimData, Mission, CommunityPatches, game). SEnvMgrNet.h includes SimData/SimData.h; ENV_MISSION and the
  ENV_AT(EnvMissionInfo *, ...) reads go through m_mission; EnvMissionInfo goes. V1, accepted (codegen only):
  SEnvMgr::Animate, the two squared differences of a distance computed in other registers and added in the
  other order (IEEE addition is commutative: the same bits), and one alignment nop.
- The player and world positions: root +0x7F8 read as float[0x17 / 0x19] is m_player->local.t[0 / 2], and
  root +0xC4 +0x2240 is m_loader->root (cEngAnswer's root sector), its local.t: the locals named 'cam' are the
  player's position. The sun and moon tests read geometry->bboxMax[1] (+0x80), the moon quad geometry->texCoords
  (+0x60). V1, accepted (codegen only): SEnvMgr::UpdateTime, the two operands of one addss in swapped registers.
- Left in EnvSim (7 ENV_AT lines), identified and commented, not yet typed:
  - +0x35C, the embedded wave surface (see above).
  - +0x7EC slots 0x6E..: CMisUnitsConfig::m_pPlayers[32] (+0x1B8), the multiplayer boats' CUnit positions
    (+0x08 / +0x10). Typing it brings Mission/MisUnitsConfig.h into EnvSim.
  - +0x79C, 'EnvShipList': not ships. It is CGameSim::m_terrain (CTerrain): its sectors (CTerrainSector
    +0xC4 / +0xC8 = m_gridX / m_gridY) and m_locations (CLocation +0x14 = m_file). Members and locals renamed
    (m_sectors, m_numSectors, m_locations; the type names stay, re/'s tools use them). Typing it brings
    game/Terrain.h (needs <TVector.h> on EnvSim's include path) and replaces the VC7.1 _Tree mirror.
  V1: no change.
- RadioReports.cpp's GameSim() macro (g_pGame + 0xd8) is an inline over SH3/Game.h's CGame::m_sim (the block
  keeps its three lines: the file uses #line). V1: no change.
- RadioReports.cpp's SIMSTR macro (sim + 0x948) is CGameSim::m_getString (66 calls; the #define line became a
  comment, the line numbers stay). V1: no change.
- Kernel.h's sCamera: the eleven _unk_ floats are named from SetParameters (0x1000f7d0): viewLeft / viewTop /
  viewRight / viewBottom (+0xB4..), centerX / centerY (+0xD8), scaleX / aspect / scaleY (+0xE4..), pixelX /
  pixelY (+0x100). 97 uses in Kernel, camera, game and PageEventCamera; SunHalo's CAM_ASPECT reads scaleY.
  Modernization.cpp's MODCAM macro goes (59 reads are members through Cam()); MODCAMI stays only for the
  layout entry's dword save / restore loop, its offsets are offsetof(sCamera, ...). V1: no change.
- ParticleGenerator.cpp's CAMERA_LIGHTS / CAMERA_NUMLIGHTS / LIGHT_COLOR read sCamera::lights / nLights and
  sLight::lit; SubTorpedoSys.cpp's GEO_F reads are geometry->bboxMin / bboxMax. V1: no change.
- SH3Sim: Hydro.cpp's HYD_GEO (13) and Submarine.cpp's SUB_GEO (8) read sObject::geometry->bboxMin / bboxMax
  (Submarine through TargetGeo(void *target), the part controllers' untyped target). V1, accepted (codegen
  only): obj_Hydro::Init, two commutative addss with their operands in swapped registers (same loads, stores).
- AIShip.cpp's SHIP_F (37 reads) and cmdr_AIShip::vf38's other raw reads (+0x320 propeller records, +0x130
  SSimFound::m_p) are obj_Hydro / unit_Ship members (includes Sim/Hydro.h; SShipRecView removed, its one other
  user reads m_pRecs->m_pOwner->m_f18). Cast macros AIHydro / AIShipOf / AIHydroLen / AIHydroBeam: inline
  functions moved blocks and replaced a maxss (not taken). V1, accepted (codegen only): cmdr_AIShip::vf38, the
  two products of dx * vV[0] + dz * vV[2] in swapped registers.
- Sim/Hydro.h's SShipRec holds floats: m_fOrder / m_fTarget / m_fRate / m_fEffRate / m_fAngle (were int
  m_n0 / 8 / C / 14 / 18). The float puns in Ship, Submarine, Airplane, AIShip and SimNet go; Submarine.cpp's
  REC_F (12) reads members. SimNet keeps a bit copy (the pun is on its int buffer) and serialises with
  SimSerInt((int *)&...). V1: no change.
- sh3commands: CC_FIELD and GPS_FIELD go. GPS_NO_EXTERNAL_CAMS reads GameplaySettings::m_bSwitch[13]
  (NoExternalView); CONTACT_HEADING reads sUnitContact::m_samples[0].m_fHeading (CameraCmd_decls.h includes
  Mission/MisContacts.h). V1: no change.
- Sound: SMicrophone::Action's 12 FLD reads are obj->world.m / .t (obj is the sObject target), and the two
  +0x6c Transform3D casts are ->world. V1, accepted (codegen only): SMicrophone::Action, the inlined
  MulTransform's translation rows 1 and 2 add their first two products in swapped order (a + b vs b + a; the
  three stored sums checked symbolically: same products, same order otherwise).
- camera: FreeMove / Spherical's geometry + 0x80 reads are bboxMax[1]. V1: no change. Then:
  - (done, user decision 2026-12-10: add the include path) the owner as CGameSim: +0x7F8 m_player
    (ElasticPendulum, ShocksCollision x2, SubFolow), +0x900 m_900 / +0x904 m_postEffect (CameraEffects, 9)
    through CBScene.h's CamScene(). CameraBehavior gets /I MessageNet (vcxproj; build.json, marked as ours)
    for GameSim.h's IMessageNet.h. V1: no change. SH3Sound and SH3Controllers get the same when theirs go.
- SH3Sound: /I MessageNet (vcxproj; build.json, marked as ours); SdScene.h (via SdCommon.h's end) includes
  game/GameSim.h and gives SdScene(owner). 18 scene reads are members: +0x3D0 m_water.m_sea.m_windSpeed,
  +0x7F8 m_player, +0x7FC m_controlRoom, +0xC4 +0x2240 m_loader->World(); +0x83C is m_gameInfo. V1: no change.
  Left: CGameInfo's m_1da484 / m_1fea58 (SdSubCtl, SdMusic) as FLD on m_gameInfo: game/gameinfo.h needs the
  Mission headers' include paths (TVector.h). The other SH3Sound FLD reads (SH3Sim units, sounds) next.
- SH3Controllers, the Kernel types: ~55 FLD reads in 16 files are sObject (parent, child, geometry, name, pprev,
  local.flag, world, _unk_0xb1), sGeometry (numMaterials, materials, center, radius, bboxMin, _unk_0xa5),
  sMaterial (_unk_0xa4 / _unk_0xa6), sTexture (_unk_0x38), sCamera (zFar ... projZOffset, worldObject, lights,
  nLights, world), sLight (dirty), sController (running) and sAutoList (next) members. V1, accepted (codegen
  only): Lod::BeforeRender, one commutative addss with its operands in swapped registers. Kept as FLD:
  BumpMap::BeforeRender's sLight::lit reads (typed, as casts or as sLight * locals, VS2022 changes the stack
  layout after VectorInverseRotate; not taken), sMaterial +0x40 / 0x4C / 0x80 / 0xA0 and sGeometry +0x64 / 0xA8
  (not in the client views, or int slots holding other types), sObject +0xA0 / 0xA8 / 0xB0 and sCamera +0x08
  (int / byte slots read as pointers or bool).
- SH3Controllers, the scene: /I MessageNet (vcxproj; build.json, marked as ours); CtlScene.h (GameSim.h),
  included only by BirdCtrl, ShellCounter and, at their ends, Flag.h / UnitMark.h (from SH3CtlCommon.h it
  broke Label.cpp's itoa). m_player (BirdCtrl, ShellCounter, UnitMark), m_terrain (BirdCtrl, still read
  through its BirdUnitGrid view of CTerrain), m_libObjects, m_loader->World(), m_water.m_sea.m_windDir /
  m_windSpeed (Flag) and m_gameInfo (ShellCounter; CGameInfo's fields stay offsets). V1, accepted (codegen
  only): BirdCtrl::FindBirdGroup, the m_terrain load now before the three dir[i] = 0 stores (source order).
- SH3Sound: SdCommon.h's SoundSource view fills its padding with Sound/SSource.h's names (SoundInfo's
  waveName .. volumeVar; m_b290, m_fFinalVolume, m_b298..m_b29A; m_szIdent is 0x20 as in SSource.h). 19 FLD
  reads on sound sources are members (is3D, play, minRadius, maxRadius, m_b290, m_fFinalVolume, m_b299,
  m_b29A); SdShipCtl's geometry radius, SHSound's sCamera viewportBottom. V1: no change.
  Left in SH3Sound (~45 FLD), identified: the SH3Sim propulsion unit (unit_Ship: +0x40 CSimController::
  m_bStarted, +0x314 m_300.m_f14, +0x320 m_pRecs->m_fRate) and SonarTarget (+0x88 / +0x90): Sim/Sim.h's own
  CGameSim view clashes with game/GameSim.h and its GameplaySettings.h / SimMessages.h resolve only from SH3Sim/
  (the SUnitPos blocker: shared SH3Sim headers first). Sound.act's receiver (g_pListener +0x40 position) and
  SoundPlaylist2 (the gramophone, +0x340..+0x3B0): Sound/*.h views not shared yet. CGameInfo (2), the sky's
  weather object (+0x404), the sonar sensor (+0xAC), SdDetect's contact records, SdSplashWave's sub-objects
  and sObject +0xA0 (an int slot read as the controller list).
- Shared SH3Sim headers, step 1: Sim/Sim.h's FITTED CGameSim stand-in (m_pScene +0xC4, m_814) is gone:
  'class CGameSim;' (the block keeps its 16 lines: the attested __LINE__s 237 / 252). The new Sim/SimScene.h
  (windows.h, game/GameSim.h) is included by the four TUs that read its members (Sim, SimNet, AIShip,
  AIAirplane): World() / m_pScene + 0x2240 is m_loader->World(), m_814 the real member. Bold.cpp passes the
  scene as (sObject *)m_pGame. Sim.h includes ../Utils/GameplaySettings.h and ../SH3Sim/SimMessages.h by
  path (were found through SH3Sim's /I and TU folder). SH3Sim gets /I MessageNet (vcxproj, build.json).
  V1, accepted (codegen only): CSimTorpedoNet::OnNetMessage (the two scene loads between stack copies),
  cmdr_AIAirplane::vf37 (the two products of a sum in swapped registers).
- Shared SH3Sim headers, step 2 (first outside user): SH3Sound's SdSim.h includes Sim/Hydro.h and SonarCtl.h.
  The propulsion object (SHIP_CLASSID) reads are unit_Ship members (m_bStarted, m_300.m_f14,
  m_pRecs->m_fRate; SdShipCtl, SdSubCtl, SdAirplane) and the hydrophone targets' +0x88 / +0x90 are
  SonarTarget::m_pSound / m_fVolume (23 reads). V1: no change.
- Shared SH3Sim headers, step 3: unit_Submarine and its records (SSub358 .. SSub478, SUBMARINE_CLASSID) move
  from SH3Sim/Submarine.cpp to the new Sim/Submarine.h; unit_SubmarineClass stays in the TU. V1: no change.
- SUnitPos goes (first sh3.exe user of the shared headers): GetUnitPosition takes SH3Sim's obj_Hydro and
  returns *(CEarthCoords *)u->m_p (SSimFound::m_p, the game's record of the unit); Mission/UnitUtils.cpp
  includes Sim/Hydro.h; CrewAI's two callers cast to obj_Hydro **. V1: no change, the symbol renamed
  (?GetUnitPosition@@..PAVobj_Hydro@@..; re/tools/data/sh3exe_build/sh3.order updated).
- Submarine view merge, 1 of 3: sh3commands' Submarine view (SubCmd_decls.h) is gone; SubCmd uses SH3Sim's
  unit_Submarine. Sim/Submarine.h names what sh3.exe showed: SSub358 / SSub398 hold the loaded properties
  and, after Init, the doubles m_dCapacity / m_dLeft (fuel, battery; SSub358's +0x10 also m_fUse), +0x494
  m_pWeapons, +0x498 m_pDecoys, +0x4A0 m_pParts[6] (the masts: [0] / [1] periscopes, [5] snorkel; was m_p4A0).
  sh3.exe's names were wrong at +0x358..+0x368 (the 'turn' members are the fuel and its use); +0xB4 is
  m_Frame.t[1], +0x180 m_f180, +0x2A8 m_v2A0.v[2], +0x320 m_pRecs, slots 41 / 44 vf41 / vf44. The
  sub-system classes (WeaponSystem, SubPeriscope, SubSnorkel, SubDecoys) stay views, reached by casts.
  V1: no change; AimGun and SelectGunCompartment renamed (sh3.order updated).
- Submarine view merge, 2 of 3: Mission's SPlayerBoatCtl (PlayerBoatCtl.h) is unit_Submarine too (controller
  0x2e7a6593 = SUBMARINE_CLASSID): GetEntries / GetUnitEntries are slots 17 / 20 (Get44980 / Get45988), m_dir
  is m_vV (+0xF4, the velocity), m_pOwnUnit is SSimFound::m_p, m_pTubes is m_pWeapons. SSceneEntry stays.
  V1, accepted (data placement only): OrdersQueue::Execute, SetSoundVariant (two TUs order their globals
  differently with the Sim headers; same variables). CMisSelection's ctor renamed (not in sh3.order).
- Submarine view merge, 3 of 3: Mission's SCrewUnitView (MisFight_views.h) is unit_Ship (the crews' unit, any
  ship): m_pPos is SSimFound::m_p, m_pGuns is m_2B8.m_pGuns (Sim/Hydro.h: SShip3's b / c named m_pGuns /
  m_pLights in unions, the armament's lists, as AICmdr.h's SSimArmament). The unit's target reads
  ((void **)u)[0x2c / 4] are sController::target (CrewAI). V1: no change.
- Sub-system views, 1 of 2 (SH3Sim): wpn_SubTorpedoSys (with STorpTube / STorpBank / STorpPair) and
  wpn_BoldsLauncher move to Sim/SubTorpedoSys.h and Sim/BoldsLauncher.h. unit_Submarine's slots are typed:
  m_pWeapons wpn_SubTorpedoSys *, m_pDecoys wpn_BoldsLauncher *, m_pHull (was m_n49C; the conning tower),
  m_pParts obj_Extensible *[6]. The systems' Init registrations (+0x494, +0x498, +0x49C, +0x4A0 + type x 4)
  take the members' addresses; AIHumanSub's +0x494 +0xC4 / +0xE4 are m_pWeapons->m_Banks[0 / 1].m_p10.
  Submarine.cpp's CSimSubPart view goes: the masts' slot 28 is obj_Extensible::GetHeight, Message 3 calls
  SetHeight (the periscope order), the propellers' parts are read as sController.
  V1, accepted (codegen only): unit_Submarine::Message (the height pushed through movss, same bits).
- Sub-system views, 2 of 2 (sh3.exe): SubCmd_decls.h's WeaponSystem / WeaponEntry, SubPeriscope, SubSnorkel and
  SubDecoys go: wpn_SubTorpedoSys (m_pTubes, m_nTubes, vf32 the fire order; a tube's +0x34 is m_n20[5]), STorpTube
  (m_pTorpedo: the GameObject view stays), obj_Extensible for the periscopes and the snorkel (slot 28 GetHeight,
  slot 29 SetHeight, which sh3.exe called SetTarget; the snorkel's +0xB4 / +0xB8 / +0xC8 are m_fB4 / m_fB8 / m_fC8)
  and wpn_BoldsLauncher::Fire. Sim/SubTorpedoSys.h forward-declares amun_Torpedo: Torpedo.h's Amun.h has a
  CUnit stand-in that clashes with sh3.exe's CUnit (replaced since: see the next entry).
  V1, accepted (codegen only): SubCmd::ExecuteCmd (the snorkel's heights: movss, and 0.0f stored, same values).
- Sim/Amun.h's CUnit stand-in goes: Amun.h includes SimData.h, whose CUnit has the same vtable slots (0-3, the
  destructor in 4), size 0xC8 and m_eType at +0x4C (amun_Bold's sonar contact). V1: no change.
- Sim/AICmdr.h's SAIGroup / SAIFormation go: the AI's unit record is SimData's CUnit, its formation the
  CUnitGroup. SAIGroup +0x28 / +0x2C / +0x34 = m_waypoints.m_data / m_size / m_nCurWaypoint, +0x4C m_eType,
  +0x5C m_nSide, +0x74 m_pFormation = m_pGroup, +0x7C m_n7C = m_fSpeed, +0x98 m_nSkill = m_nCrewRating,
  +0xB5 m_bDockedShip, +0xC0 m_nFlags; SAIFormation +0x28 / +0x2C = m_units.m_data / m_size, +0x34 m_pLeader.
  The commander (+0x04) is CTypeID::m_lTypeID, read and set through SimUnitCmdr (AICmdr.h).
  SSimFound::m_p (every obj_Hydro's +0x130) is typed CUnit*: the AI's, Hydro's, Submarine's, Bold's,
  BoldsLauncher's and Torpedo's `unit + 0x130` reads and `((float *)m_p)[n]` go (m_fY, m_fHeading,
  m_fSpeed); the waypoints are CWaypoint (m_nJumpTo, m_nJumpChance, m_fSpeed, the CMapPos doubles), the
  leader's record CUnit. cmdr_AIUnit::m_pGroup is renamed m_pRecord (a CUnit; CUnit::m_pGroup is the
  formation). LeaveFormation promotes `o` (the value it has just tested; the re-index read it again).
  V1, accepted (codegen only): cmdr_AIUnit / cmdr_AIAirplane::LeaveFormation (registers), cmdr_AIShip::vf32,
  vf37, vf38 and cmdr_AIAirplane::vf37 (the operands of commutative mulss / addss in another order, same
  values), sh3.exe OrdersQueue::Execute and SetSoundVariant (globals placed differently).
- unit_Airplane moves to Sim/Airplane.h (from Airplane.cpp); its views go: AIAirplane.cpp's SSimAirplaneView and
  CSimBombView, SimNet.cpp's SSimAirplaneView, Amun.h's SSimBombBay. +0x3D0 m_nBombs and +0x3D4 m_pBombs are the
  bomb bay (amun_Bomb::Init links its m_List there; the destructor clears the first bomb's pprev: the 'unknown
  owner' was the bay), +0x3D8 m_fOrderSpeed (a union with m_n3D8, Message 2's p2 bits), +0x3DC m_fMinHeight,
  +0x3E0 m_vTarget. The AI's +0x2A8 = m_v2A0.v[2], +0x318 = m_300.m_f18 (max_speed), +0x340 = m_n340 (the
  controller found in Init, 0x39D3571B), the bombs amun_Bomb (Release, slot 27).
  V1, accepted (codegen only): cmdr_AIAirplane::vf37 (the two products of a sum in the other registers).
- CommunityPatches' raw reads: CPHsieCrew.cpp's At<> reads use the game's headers (game/gameinfo.h,
  SH3/Pages/PageBarracks.h): g_crew[i].id (SCrewRec), CGame::m_sim -> CGameSim::m_gameInfo (Career() returns
  CGameInfo*) -> m_bSilentRunning, CGame::m_barracks -> m_1d38[0] (MenuItem) -> m_state's low byte, SZoneNode ->
  next / m_zone -> SDamageZone::m_damage, MenuCmd::m_curCmd, g_pSim->m_loader->root->controllers. Left by offset:
  that controller's +0x4c and the object's +0xb4 / +0xb8 (the U-tanker's second store; class not recovered).
  CPStieblerSim's CpContact view and CPHsieSensors' +0x68 read are Mission/MisContacts.h's sUnitContact
  (+0x68 = m_samples[0].m_fSpeed, the newest report's speed). V1: no change.
- SH3Sim's raw reads, 1: the game root through Sim/SimScene.h's CGameSim (m_time.wYear, m_818, m_terrain, m_player,
  m_b4, m_gameInfo; the sea's Height through (CSimSea *)&m_pGame->m_water: its vftable, not a direct call to
  sh3.exe's CWaterObject) in AIShip, AIUnit, AIHumanSub, Extensible, Ship, Submarine, Torpedo. Sim/Hydro.h:
  SShip300's m_n0 / m_n4 are float *m_pOn / m_pDamage (the bound game values), unit_Ship's m_n330[3] the weapon
  lists m_pRacks / m_pKGuns / m_pHedgehogs (DCRack, KGun, Hedgehog link their m_List there; AIShip reads them).
  AIShip's unit reads: +0x2A8 m_v2A0.v[2], +0x318 m_300.m_f18, +0x300 m_300.m_pOn, +0x324 m_nRecs, +0x29C m_n29C,
  +0x344 m_n344. Left: CGameInfo +0x3C.. (AIHumanSub), CTerrain +8, the CSimAIWpn view's +0xDC / +0xE8 / +0x14C.
  V1, accepted (codegen only): cmdr_AIShip::vf37 (commutative mulss operands, a three-term sum's first two
  products added in the other order).
- SH3Sim's raw reads, 2: Kernel.h's engine members: sGeometry bboxMin / bboxMax / radius (AIFight, AIShip,
  Extensible's SimGeomMin / SimGeomMax, SubTorpedoSys, Torpedo); sLight color / intensity, sSphericalLight::range,
  sConicLight::angle (Sim, SimUnit). CGameSim m_player (AIFight's SimPlayer), m_time.wYear / wMonth (Torpedo's
  SimDateBefore; SimScene.h moved up to the Hydro.h include). obj_Hydro m_f180 / m_n188 / m_n18C / m_v2A0,
  unit_Submarine m_f34C, unit_Ship m_n340 / m_n344 / the weapon lists (Extensible, AIFight, SubTorpedoSys,
  SimNet's SIM_UNIT_LIST). Left: sGeometry +0xA8 (written as a float 1.0, declared int _unk_0xa8), the AI weapon
  view, CAIPoint / cmdr_AIShip m_p164 fields, Cannon / Turret shells, Hydro's gauges, SimNet's +0x370.
  V1, accepted (codegen only): cmdr_AIShip::vf38 (a two-product sum's operand registers swapped).
- New Sim/DCRack.h, Sim/KGun.h, Sim/Hedgehog.h: wpn_DCRack (+ SDCRackRec), wpn_KGun (+ SKGunRec; needs
  SimInline.h first), wpn_Hedgehog and their class ids, moved out of their .cpp files. AIShip's CSimAIWpn /
  CSimAIKGun views are gone: SimAIShipAttack drives the real classes (wpn_DCRack::Drop, wpn_KGun::Fire,
  wpn_Hedgehog::Fire; m_fDC / m_nE8 / m_f14C read as the ints / float they hold, m_nB4, m_fB8).
  V1, accepted (codegen only): SimAIShipAttack (the hedgehog's two 0 arguments are floats now: sub esp + two
  mov 0 instead of two push 0, the same stack bits).
- SH3Sim's raw reads, 3: sObject / sGeometry / sController members. obj_Hydro::Init's and unit_Ship's hull box
  (sGeometry *g = t->geometry; bboxMin / bboxMax), Cannon's barrel recoil (b->local.t[i] = b->local.m[i][2] * ..,
  local.flag), Turret's train (local.flag) and target height (world.t[1]), AIFight's star-shell check
  (world.t[STAB_FIX_SEL(.., 0, 2)]), AIUnit's Detach (sController::target), Hedgehog's mount object
  (geometry->bboxMin[2]); sGeometry +0xA8 (Hedgehog, KGun) as *(float *)&geometry->_unk_0xa8.
  V1, accepted (codegen only): obj_Hydro::Init (a sum's operands swapped; a register).
- New game/UnitInstance.h (CUnitInstance, out of scene.h; +0x2c is SelTarget *m_selTarget, was sVirtual *m_extra)
  and Mission/SelTarget.h (SelTarget, out of MisContacts.h). Mission/MisContacts.h's SContactHolder view is gone:
  sUnitContact::m_pSubObj is a CUnitInstance* (m_pUnit -> m_unit, m_pTarget -> m_selTarget in MisContacts,
  MisSelection, MisTargeting, MapTools, PageBinocular, gameinfo, SubCmd). SH3Sim's CostalDefense / Hydro read
  CUnitInstance::m_unit (was +0x28). V1: PASS.
- AIFight's star-shell z (world.t[2]); AIShip / AIHumanSub SIM-116 weapon loops: CSimAttached::m_pA8. V1: PASS.
- cmdr_AIShip::m_p164 is a CAIShipGroup * (was cmdr_AIShip *, cast at every use): +0x14 m_Link, +0xA4
  m_Point.m_Link.m_pTarget. V1: PASS.
- New SH3Collisions/RayHit.h: SRayHit (out of ColisionableObject.h). Sim/Amun.h's SSimHit view is gone: the hit
  manager's Trace / Explode and amun_Torpedo::Detonate use SRayHit; the ammo's slot 26 Hit(CSimController *by) is
  Hit(SRayHit *hit) (SH3Collisions calls it as OnHitTarget(SRayHit *)): by + 0x58 -> m_pBody, (float *)by ->
  m_vPoint, Torpedo's hit + 0x18 / + 0x24 -> m_vNormal / m_vDir (Bold, DepthCharge, Torpedo, Shell). sh3sim.json
  (dll_check, func_eq) names updated. V1: PASS (the three Hit renamed only).
- New Sim/AIHumanSub.h: cmdr_AIHumanSub (out of AIHumanSub.cpp); AIFight's hp is &((cmdr_AIHumanSub *)u)->m_Point
  (was u + 0x198). V1: PASS.
- CSimTargetMsg::OnReceive: the addressee is a CSimNetCtl, its CSimObjMsg base at +0x40 ((CSimObjMsg *)(CSimNetCtl *)
  m_pTarget, SimMessages.cpp includes Sim.h). SimSerShipRec: the electric engine record is (SShip300 *)&unit_Submarine::
  m_370 (SSub370 keeps SShip300's layout plus the two modes; not an SShip300 member: its destructor would free the
  buffers that ~unit_Submarine frees). V1: PASS.
- New Sim/SimLabel.h: _SimLabel (out of SimLabel.cpp); SimSetVisibleIf reads m_nLabel. Sim.cpp's SimDetach and
  SH3Collisions' ReparentChildren (DamageMessages.cpp) reset the particle generators through Particles/
  ParticleGenerator.h's ParticleGeneratorBase (m_fAge = 1, m_RunMode = RUN_STOP; was +0x80 / +0x40). V1: PASS.
- Kernel.h's client sTransform3DController: the padding is the DLL view's members (tr, pivot, post, length; one
  line, the DLL view's __LINE__ unchanged). DCRack::Init: the barrel's animation is that controller (its 0x19 / 0x16
  tracks sKeyController keyCount / keyTimes / keyValues; +0x90 / +0xC4 its pivot / post). V1: PASS.
- SH3Collisions' raw reads, 1: the game's scene root through Sim/SimScene.h's CGameSim (SH3Collisions gets
  ../MessageNet/ in its include path, vcxproj and build.json, as SH3Sim): m_818 (the collision manager), m_b4
  (the equipment library; DamageEffects, ObjectRemains, SH3CollisionEffects), m_player (SH3CollisionEffects,
  SH3ColManager's SCENE_COMMANDS), m_terrain, m_loader->root->local.t (SCENE_VIEW / VIEW_ORIGIN); sGeometry
  numFaces / bboxMin (SH3ColManager, Debris); sCamera viewRight / viewBottom (StaticObject). V1: PASS.
- SH3CollisionEffects' COL_* macros use ColisionableObject's members (target, the CCollisionFx base and its
  m_pEffect, m_pBody->m_fMass, m_fArmor). COL_FX converts through a reference: a pointer cast to the base adds a
  null test (col ? col + 0x74 : 0) the original does not have. V1: PASS. Left in SH3Collisions: AmmoDamageInfo.h's
  CArmorInfo / CHitTarget views, ColisionableObject.cpp's SZonesPropsData view (SH3ZonesProps' data), the
  g_pZonesProps / CZone / zone-state reads, DamageEffects' m_vDir from ColisionableObject.cpp, CPCollisions, Explossive.
- New SH3Collisions/SH3ZonesProps.h: CZoneType, SZoneEffect, SCargoType, CZonesProps, CZonesPropsData (class
  0x346F3CD1), IZonesSweep, the MSG_ZP ids, out of SH3ZonesProps.cpp. Its views are gone: ColisionableObject.cpp's
  CZoneTypeV / SZonesPropsData, DamageEffects.cpp's CZoneType stub, SZoneEffectV, CZoneTypeV, SCargoV, SZonesPropsV
  (ZPROPS), SH3ZonesCtrl.h's CZoneTypeV (CZoneState::GetType returns CZoneType *; dll_check name updated). The
  views' member names give way to the loader's (by offset): +0x08 m_fFlotability, +0x14 m_fCriticFlotation
  (was m_f14 / m_fWaterLimit), +0x18 m_fCrashDepth (m_fFlood), +0x1C m_fExplodingTime (m_fMaxDamage), +0x24
  m_fCriticalChance (m_fChance), +0x28 m_bDestructible (m_bCritical), +0x2C m_nCategory (m_nOwner), +0x30 m_nCargo
  (m_nHitPoints), +0x34 m_nFather (m_nLinkType), +0x3C m_nHitPoints (m_nValue); CZonesProps m_pTypeNames,
  m_fExplosionRange, SCargoType::m_pExplosion; ColisionableObject's m_nDefault index keeps the view's unsigned
  short ((unsigned short) cast). g_pZonesProps + 0x44 / + 0x2C are m_fCollisionFactor / m_nTypes; SH3ZonesCtrl's
  zone-state + 0x10 is m_pZone. V1: PASS (GetType renamed only).
- SH3Sim's Hydro: the game's 'gauges' (class 0x346F3CD1) are SH3Collisions' CZonesPropsData; their reads are
  m_pProps->m_pTypes[kind].m_fFlotability (Hydro.cpp includes SH3ZonesProps.h). SH3Sim has no raw offset reads
  left. Next item: SH3Sim's CSimValueSrc (class 0x1D477B17, 0x68-byte entries at +0x38) / CSimValueObj look like
  SH3Collisions' CZonesCtrl / CZoneState / CZone (also Mission's SelPointSet, Sensors' SRangeInst). V1: PASS.
- SH3Collisions' AmmoDamageInfo.h views go: CHitTarget is SRayHit (+0x40 m_pHit, +0x50 m_pZone, +0x54 m_pZoneType,
  +0x5C m_pColObj), CArmorInfo::GetArmor is ColisionableObject::GetArmor(CZone *, CZoneType *) (+0xB0 m_fArmor).
  sAmmoDamageInfo::Penetrates(sObject *, SRayHit *); SRayHit::m_pZoneType is a CZoneType *. dll_check / func_eq names
  updated. V1 codegen-only: ApplyDamage keeps the GetDamage pointer in expl's dead slot (+0x0C, expl in esi) instead
  of hit's (+0x10); Penetrates differs only by the renamed call.
- New SH3Collisions/DamageEffects.h: the DamageEffects controller class (out of DamageEffects.cpp). ColisionableObject's
  CreateDamage sets its m_vDir (was de + 0x9C). Debris.cpp's views go: DamageEffects, CZonesCtrl (+0x38 m_pStates),
  CZone (the 0x68-byte CZoneState: SetDamage), CZonesMesh (slot 3 AddBox, whose m_nType is set; slot 7 SplitBox;
  +0x10 m_nBoxes) and its TListNode copy; it includes SH3ZonesCtrl.h. Debris' new DamageEffects is ::new (the
  original's global delete on the unwind path, not TColMessage's fitted one). V1 codegen-only: Debris::Action passes
  SetDamage's float 0 delay with mov [esp], 0 instead of push 0 (branch offsets follow).
- New Kernel/RayTracing.h: sRayTracingParams (sObject::rtp's type; KERNEL_API for the clients, plain in the DLL).
  KernelImpl_Object.h and SH3Collisions' SH3ColManager, StaticObject, TerrainCollider include it instead of their
  copies. Left: SH3Controllers/RayTracedHalo.cpp's copy (the file uses __LINE__) and Mission/TerrainRay.h's
  STerrainRay view (with the Mission views). V1: PASS.
- New SH3Collisions/StaticObject.h: CStaticObject, CCellGrid, Vec3 (with TerrainCollider's operator-=), the
  TListNode (guarded, as ColisionableObject.h) and g_StaticObjects, out of StaticObject.cpp. Views gone:
  TerrainCollider's Vec3 / CCellGridV / CCellGrid / CStaticObjectV, SH3ColManager's CStaticCollider (SphereHit takes
  a CStaticObject *; func_eq name updated), Explossive's CCellGrid (its so + 0x4C is m_pGrid, found by
  STATICOBJECT_CLASSID). V1: PASS.
- SH3ColManager::Explode: its EXPLOSSIVE_CLASSID (0x3689B344) was SH3Sim's CSimAmmo (Sim/Amun.h; CExplossive is
  0x5AAF21C3, its TRuntime export), now SIMAMMO_CLASSID; ammo + 0x50 is CSimController::m_bMaster (includes
  ../Sim/Sim.h), info + 0x28 sAmmoDamageInfo::m_fMaxRadius (AMMOINFO_CLASSID is AmmoDamageInfo.h's
  AMMODAMAGEINFO_CLASSID). The comment is corrected. V1: PASS.
- SH3Collisions' IExplosive (the hit listeners) is typed: OnHit(SRayHit *), OnCollision(SColPair *),
  OnImpact(STerrainHit *) (were char *); CHitListeners::OnHit and ColisionableObject::NotifyImpact follow. The
  implementations' raw reads go: CExplossive hit + 0x40 / + 0x38 (SRayHit / STerrainHit m_pHit),
  SH3CollisionEffects hit + 0x44 (SRayHit::m_pSource), ShipDamageState's sHitInfo view (+0x4C SRayHit::m_fDamage,
  +0x40 / +0x44 SColPair m_fEnergyA / B) and its COL-13 + 0x34 / + 0x2C (STerrainHit m_pObject / m_fEnergy).
  dll_check / func_eq names updated. Left: camera's ICollisionListener (ShocksCollision.h) is another view of
  IExplosive (slot names differ: its OnCollision(float *) is slot 1, OnHit). V1: PASS (13 renames only).
- DamageMessages.cpp's SDamageEffectsV view goes (DamageEffects.h): CSaveDamageMessage::Serialize reaches the
  DamageEffects from its CDamageMessage base (+0x40) by a reference conversion (no null test, as the original).
  V1 codegen-only: the function addresses the members from the message pointer (ebp = o, [o + 0x38] = de + 0x78)
  instead of from de (one more register saved).
- SH3Collisions' obj_Hydro views go: Debris.cpp's CHydro and DamageEffects.cpp's CHydroV (and its int-indexed h)
  use SH3Sim's Sim/Hydro.h. Slot 22 (Debris' Start, DamageEffects' Settle) is obj_Hydro::Init; +0x40 m_bStarted,
  +0x5C m_I (its diagonal halved), +0x80 m_vCenter, +0x17C m_f17C (mass), +0x180 / +0x184, +0x194 m_Coef[2],
  +0x1BC m_List, +0x294 m_n294; slot 29 ApplyImpulse. V1: PASS.
- SH3ColManager::RayCollide's source is the shot (SH3Sim's CSimAmmo, Sim/Amun.h now included for it and
  SIMAMMO_CLASSID): src[0x9C] is m_b9C, src + 0x84 m_Link.m_pTarget (the unit that fired it, skipped). V1: PASS.
- SH3ZonesProps' owner + 0xB4 is CGameSim::m_b4 (the equipment object library; includes Sim/SimScene.h).
  CZonesCtrl::Load's list - 0x20 / + 4 are its owner object (offsetof(sObject, subObjects)) and its controllers.
  V1 codegen-only: Load computes the owner once (the - 0x20 hoisted) and reads its name at [owner + 0x1C].
- ScalableParticleEffect's m_pGen is a ParticleGeneratorBase * (Particles/ParticleGenerator.h): + 0x40 m_RunMode
  (RUN_STOP), + 0x44..0x58 the six scales, + 0x80 m_fAge, + 0x84 / + 0x88 m_EmissionArea. V1: PASS.
- New SH3Collisions/SH3ColManager.h: SH3ColManager, COLMANAGER_CLASSID, MSG_GET_COLMGR. The CColMgrV views of
  Explossive, DamageEffects and TerrainCollider go (TerrainCollider's int m_n68 is SH3ColManager *m_pColMgr);
  SH3CollisionEffects' IEventSource view (EVENTSOURCE_CLASSID / MSG_GET_EVENTSOURCE, AddListener / RemoveListener)
  is IHitListeners (Register / Unregister); the duplicate defines of ColisionableObject / ShipDamageState go.
  V1: PASS.
- SH3CollisionEffects' CEffectCtl view (class 0xB056FA34, + 0x60 m_fDuration) is Particles' ParticleGeneratorBase
  (PARTICLEGENERATORBASE_CLASSID, m_LifeTime). V1: PASS.
- New SH3Collisions/ScalableParticleEffect.h (class 0x36BAFC7F, MSG_SPE_UNBIND). DamageEffects' CEffectCtlV (its
  EFFECTCTL_CLASSID, 'another DLL') and DamageMessages' CPlayCtl were views of it: their slot-14 Start / Play is
  Bind(bound, source, offset, children, factor, absolute). V1 codegen-only: ReparentChildren passes the float 0
  offset with mov [esp], 0 instead of push 0. Next: SH3Sim's views of it (Funnel's CSimSmokeCtl, Ship's
  CSimFxCtl, Sim.cpp's 0x36BAFC7F test).
- SH3Sim's ScalableParticleEffect views go: Funnel's CSimSmokeCtl and Ship's CSimFxCtl (slot 14 Attach is Bind),
  Sim.cpp's 0x36BAFC7F test (SCALABLEPARTICLEEFFECT_CLASSID). Funnel reads its ship as unit_Ship (includes
  Hydro.h): + 0x324 m_nRecs, + 0x308 m_300.m_p8 (the rpm ratios). SimUnlink, copied in AICmdr.h and Funnel.cpp,
  is one definition at the end of Sim/Sim.h (after _SimMan's __LINE__ uses). V1 codegen-only: obj_Funnel::Init
  passes Bind's float 0 offset with mov [esp], 0 instead of push 0.
- CZonesMesh::m_pAll / m_n18 are m_pColSpheres / m_nColSpheres, a CSphereZone * (BuildCollision allocates
  CSphereZone[]: the collision spheres); the (CSphereZone *) casts and DamageEffects' i * 0x2C stride go.
  ZoneShapeData goes: a sphere zone's + 0x28 is ((CSphereZone *)zone)->m_fRadius. V1 codegen-only:
  CZoneState::Update (xmm allocation; its dot product adds the first two products in swapped order, a
  commutative add) and SphereObjectHit (xmm allocation, a temporary at [esp + 0x38] instead of + 0x24).
- DamageEffects::Flood indexes m_pStates[i] (was a byte offset stepped by 0x68). V1 codegen-only: the loop's
  i++ is scheduled one instruction earlier.
- ShipDamageState.cpp's views go: CZonesData (CZonesCtrl: m_pStates), CZoneInfo (CZoneState: GetType, + 0x14
  m_fLevel, + 0x1C m_fFlood), CZoneProps (CZoneType: + 0x2C m_nCategory, the compartment), its CZonesProps (the
  real one: slot 12 FindCompartment); ZONESCTRL_ID is ZONES_CLASSID. V1: PASS.
- New SH3Collisions/SH3CollisionEffects.h (the class, out of its .cpp). CPCollisions' player chain reads
  SH3CollisionEffects::m_pObject, CGameSim::m_loader, CSceneLoader::World(), sObject::controllers; the last
  + 0x4C stays raw: the world's first controller is not identified from the original (CShipDamageState,
  m_pColObject at + 0x4C, would fit). V1: PASS.
- ColisionableObject's CShooter view ('the controller that fired an ammunition (another DLL)') is SH3Sim's
  CSimAmmo, ApplyDamage's shot: + 0xA0 m_pA0, + 0x84 m_Link.m_pTarget (the firing unit), slot 25 GetSlot (was
  GetNetID), 26 Hit (was OnHitTarget). Its SHOOTER_CLASSID (0x2F39AE75) is TORPEDO_CLASSID (Sim/Torpedo.h).
  V1: PASS.
- New SH3Collisions/ObjectRemains.h (CObjectRemains); DamageEffects' one-method view and REMAINS_CLASSID go, and
  its unused IExplosiveSink. SH3Collisions now has no views left; one raw read stays (CPCollisions' + 0x4C,
  unidentified). V1: PASS.
- Correction: the SH3Sim claim above ('no raw offset reads left') came from a narrow search ((char *)x + 0x..).
  The broader pattern (*(T *)(p + 0x..) with char * p) finds 67 in SH3Sim (Submarine's SUB_F / SUBP_F macros,
  AIHumanSub, AIShip, Cannon, CPSim, Sim.cpp's CGameSim reads, SimNet, ...).
- SH3Sim's CSimValueSrc / CSimValueObj views (Hydro, Ship, Submarine, SubTorpedoSys, SimLabel) are SH3Collisions'
  CZonesCtrl (slot 11 IsValid = GetZoneCount, + 0x38 m_pStates), CZoneState (the 0x68-byte records: + 0x10 m_pZone,
  + 0x14 m_fLevel, + 0x1C m_fFlood) and CZone (+ 0x08 m_nKind = m_nType, slot 7 Value = GetCenter); the files
  include SH3ZonesCtrl.h. The bindings are by zone type (the Zones.cfg index). V1: PASS.
- SH3Sim's Sim.cpp CGameSim reads (WaveHeight, the light / waves update): + 0x7A8 / + 0x7AC / + 0x7C0 are
  m_fogAbove.start / .end, m_fogDistance; + 0x2A8.. is m_water: + 0x2D0 its geometry (the vertices), + 0x368
  m_sea.m_mesh, + 0x36C / + 0x370 / + 0x374 m_sea.m_heightScale / m_14 / m_18, + 0x3D8 m_sea.m_cutoff. V1: PASS.
- SH3Sim's AIUnit CSimTerrain view is game/Terrain.h's CTerrain::m_tiles (+ 0x08), a CTerrainTiles (slot 1
  GetHeight). game/Locations.h includes lib/include/TVector.h by relative path, so Terrain.h builds in SH3Sim.
- CPSim (ours): CPSimIntReloadPaused's sys + 0x84 is wpn_SubTorpedoSys::m_Link.m_pTarget, the boat's + 0x180 /
  + 0xB4 obj_Hydro::m_f180 (gc_height) / m_Frame.t[1]; CPSimWolfpack's fight + 0x48 is CSimController::m_pGame,
  its + 0x836 CGameSim::m_time.wMinute (the low byte, as GWX's cave). V1: PASS.
- unit_Submarine's SSub370 (m_370, the electric motors: SShip300's layout) has m_pOn / m_pDamage (were m_n0 / m_n4).
  AIHumanSub::Init's submarine reads are typed (+ 0x370 m_370.m_pOn, + 0x380 m_370.m_f10, + 0x33C m_f33C, + 0x4B8
  m_f4B8); its CGameInfo reads (m_compState[3], [4], [5], [8]) stay raw with a comment: game/gameinfo.h needs sh3's
  include paths (lib/include, Menubase). Searchlight's net state + 0x3C is sController::running; SubTorpedoSys'
  + 0x4BC is unit_Submarine::m_b4BC. V1: PASS.
- obj_Hydro::m_p298 is a SHydroWet array (new, Sim/Hydro.h: m_vPos, m_fShare, m_pLevel; was char * with 20-byte
  float arithmetic in Hydro.cpp, Submarine.cpp, AIShip). cmdr_AIShip::vf39's unit_Ship reads are typed: m_2D4.m_pNames
  (after Init the rudders' CSimAttached, + 0xA4 m_pA4 the damage), m_pRecs[i].m_pOwner->m_pC / m_p10.
  V1: obj_Hydro::Init codegen-only (a commutative addss operand order, an addss scheduled earlier, base / index
  registers swapped in one address; same instruction count).
- New Sim/Shell.h (amun_Shell, SHELL_CLASSID, out of Shell.cpp). SimNet's CSimShellView view goes; wpn_Cannon's
  Fire writes the shell's m_vC0 / m_fBC / m_fRange / m_pTrace (were + 0xC0 / + 0xBC / + 0xB8 / + 0xA8), and its
  Init reads the barrel's local.t (+ 0x5C) and geometry->bboxMax[2] (+ 0x28, + 0x84). V1: PASS.
- unit_Submarine: SSub444 (m_444) is SSub41C m_Trim[2], the two trim tanks; m_n414 / m_n418 are floats m_f414 /
  m_f418; SSub398 has m_fUse (as SSub358). Submarine.cpp's SUB_F / SUB_D / SUB_B / SUB_P / SUBP_F / SUBP_P offset
  macros go (every use is a member now). SimNet's SSimSubView / SSimSubDepth views go; CSimSubNet::SerializeState
  serializes members. sSubDepthMsg's int slots are m_fDepth / m_fLevel[2] / m_fOrder[2] / m_bBlowing[2].
  V1: codegen-only in unit_Submarine::SetEngines (base / index registers swapped), vf35 (a commutative mulss
  operand order), vf42 (a commutative addss operand order); instruction counts unchanged.
- AIShip's depth-charge attack test: + 0x114 is CSimUnit::m_v10C[2], + 0x2A8 obj_Hydro::m_v2A0.v[2]. SH3Sim's only
  raw offsets left are AIHumanSub's four CGameInfo::m_compState addresses (gameinfo.h needs sh3's include paths).
  V1: PASS.
- game/gameinfo.h is includable outside sh3: new game/gameinfo_types.h (the base headers, PAD, the player unit's
  layout, CGameSim forward, Mission/Logging.h for CLogbook) is all CGameInfo's declaration needs. gameinfo_decls.h
  is gameinfo.cpp's own header: gameinfo_types.h, its declarations, then gameinfo.h (the same declaration order as
  before: gameinfo.cpp's ordinal pin). gameinfo.cpp and the other 18 includers (CP, Menu, Mission, sh3commands,
  scene.h, GameShared.h) include gameinfo_decls.h in place of gameinfo.h (line for line); they could be narrowed
  later. Mission/MissionBase.h includes TVector.h by relative path (the images' __FILE__ strings are unchanged).
  AIHumanSub reads &CGameInfo::m_compState[3/4/5/8]: SH3Sim has no raw offset reads left. V1: PASS.
- MsgNet::IMessenger's client view: slot 7 is float GetTime() (was int vf07(); IMessengerDll.h's name and type).
  SH3Sim's five CSimClock views of it go (Cannon, KGun, SimNet, SimNetEx, SubTorpedoSys). The two IMessenger
  declarations (client vfNN view, IMessengerDll.h) remain: unifying them changes Post's argument types at sh3.exe's
  call sites (int vs float delay). V1: PASS.
- unit_Ship::m_2D4 (SShip2D4, used through (SAirWing *) casts) is SAirWing m_Rudders; SShip2D4 goes (+0x1C
  m_fAngle the order, +0x20 m_f20[0] the angle). sShipCmdMsg's m_n40 is float m_fOrder; sAirplaneCmdMsg's
  m_n40 / m_n44 are float m_fOrderSpeed / m_fMinHeight. SimNetEx's CSimIDFind stays: IIDManager::FindObject takes
  SIDNet by value, whose copy ctor is an import the original does not call. V1: PASS.
- SH3Sim's three SSimGeomBox views (Airplane, Funnel, SimUnit) are sGeometry::bboxMin / bboxMax; Torpedo's CSimSea
  is CWaterObject::GetHeight (slot 17; the call stays virtual); AIShip's CSimHeight is CTerrain::m_tiles'
  CTerrainTiles::GetHeight. Stays: unit_Submarine's (SShip300 *)&m_370 casts (typing m_370 as SShip300 adds its
  destructor to unit_Submarine's explicit frees). V1: PASS.
- unit_Ship's slot 41 vf41(float order, int prop) is OrderPropeller (prop -1: all; CP, sh3commands, SH3Sim, the
  dll_check / func_eq JSONs). AIShip's CSimShipView::Stop and AIAirplane's CSimShip41 views of it go. V1: rename
  only; cmdr_AIAirplane::vf39 codegen-only (the order 0 is a float now: push ecx / mov [esp], 0 for push 0, the
  same bits).
- Cannon / Turret: CSimTurretPart (both files) and CSimAnimView are anim.act's IExtAnim (anim/ExtAnim.h: slot 0
  SetValue, 4 / 5 GetMin / GetMax, 7 Play); Cannon's CSimCannonUnit is CSimUnitBase (m_Frame, m_vV,
  GetPointVelocity). Cannon's sObject reads: + 0x90 world.t, + 0x6C world.m. V1: PASS.
- Correction: the earlier raw-offset searches skipped pointer names with digits (m_pB4, p1); the corrected pattern
  found Cannon's (done above), AIShip's p1 + 0x84, Amun.h's geometry + 0x94, AICmdr.h's AIHost and Amun.h's
  SimHitMgr. AIShip's SSimNoise view is amun_Torpedo (s_p44984, the running torpedoes: target, m_nType, m_v114,
  m_Link); SIMMSG_AMMOHIT's p1 is the round (CSimAmmo; AIShip, AIUnit: its m_Link.m_pTarget the shooter);
  SimRadius reads sGeometry::radius. V1: PASS.
- Sim/Amun.h's CSimHitMgr stand-in and AIShip's CSimProbeMgr / CSimProbeCtl / SSimProbe views go: CGameSim::m_818
  is SH3Collisions' SH3ColManager (slot 14 RayCollide, was Trace; 16 Explode; 17 GetStaticObjects, no argument),
  its list's TListNode<CStaticObject> owners are probed with CStaticObject::Collide2, the probe is a
  sRayTracingParams. Amun.h includes SH3ColManager.h and SimScene.h. V1: data placement only (sh3.exe's
  DestroyMapViews: the map globals' addresses).
- AIAirplane's damage views (SSimWingPart, SSimPlaneWing, SSimRecOwner, SSimPlaneRec, SSimPlaneState) go: PS(u) is
  unit_Airplane; the wings' m_pObjects[0] / the records' m_p10 are CSimAttached parts (m_pA4), the records'
  m_pOwner->m_pC the per-propeller damage table, the wing's + 0x10 m_f08[2]. V1: PASS.
- Sim/AICmdr.h's CSimAIHost stand-in goes: cmdr_AIUnit::AIHost is CGameSim::m_units, Mission's CMisUnitsConfig
  (slots 5..9: OnWaypointReached, OnUnitDestroyed, DisbandGroup, DetachFromGroup, SetGroupLeader; were SetWaypoint,
  Detach, Disband, Leave, Promote). AICmdr.h declares it; new SH3Sim/SimAIHost.h defines it (MisUnitsConfig.h is
  heavy) for AIShip and AIUnit. V1: PASS.
- SimNet's SSimDCLauncher / SSimDCSlot views are wpn_DCRack (m_nRecs, m_pRecs, m_pB0) and wpn_KGun (m_nRecs,
  m_pRecs, m_pAC); SimNet includes Sim/DCRack.h and Sim/KGun.h. V1: PASS.
- SimNet's CSimSubVf view (slot 3 Set) of unit_Ship::m_n340 is sVirtual::Message, as AIAirplane already calls it
  (the controller's class 0x2FF3EF98 is not declared in this tree). V1: PASS.
- AIFight's CSimAIGun view goes: the weapons are wpn_Cannon (m_n130 flags, m_n134 class, m_n138 ammo pairs, m_n16C,
  m_n178, m_n17C, m_f180, m_b199, m_n19C, m_n1A0; slots vf28..vf35, SetTarget, vf37), the lights wpn_Searchlight
  (SetOn), moved to new Sim/Searchlight.h with SimLightSweep. wpn_Cannon::SetTarget takes a float (the fuse
  distance) and vf37 (type, n, float delay, float interval): the callers pass floats. V1: codegen only (SetTarget,
  vf37: movss for mov; cmdr_AIFight::Engage / vf33, sh3.exe's SubCmd::FireGun: the zero float args stored with mov
  [esp] instead of push 0).
- One armament interface: AICmdr.h's SSimArmament (was our view) is unit_Ship's second base (was SShipBase2:
  SShip3 + SShipZ16) and unit_CostalDefense's (was SCostal178), with a FITTED ctor; m_2B8.a is m_nLight, Mission's
  CrewAI / GunCrewHelpers read m_pWeapons (was m_2B8.m_pGuns). V1: PASS.
- _SimMan::m_pCamera (+0x58) is m_fDt, the last Update's dt (was set as a float through a cast). V1: PASS.
- Funnel's SSimSmoke stand-in is the smoke object's sObject::local (t[1], flag). V1: PASS.
- Hydro.cpp's HYD_PT / HYD_LEN / HYD_BEAM views go: obj_Hydro has m_fLength / m_fBeam (unions with m_n188 /
  m_n18C) and m_Points[10] (new SHydroPoint: m_fDraught, m_vPos, m_fShare; a union with m_n1CC, whose memset /
  memcpy stay). AIShip, AIFight, AcousticTorpedo and Airplane read the floats. V1: codegen only (obj_Hydro::Init:
  the single point's two zero stores scheduled earlier).
- Hydro.cpp's two remaining casts go: HydroToWorld takes the target's Transform3D (was a SSimFrame cast), and
  slot 32 is vf32(sObject **parts, int n) in CSimUnitBase and obj_Hydro (was (int, int)). V1: PASS (renames only).
- **SH3Sim (and Sim/) done, 2026-12-12.** No our-view / stand-in classes and no raw offset reads are left. What
  stays, and why:
  - SSimFrame (Sim/SimUnit.h): Transform3D's layout with an inline ctor. Transform3D's own ctor is a Kernel
    import that the original inlines (flag = false); using Transform3D would add the import calls.
  - CSimIDFind (SimNet.cpp, SimNetEx.cpp): IIDManager::FindObject takes SIDNet by value, and SIDNet's copy ctor
    is an import SH3Sim does not use; the view passes the ID as one dword, as the original does.
  - The (SShip300 *)&m_370 casts (Submarine.cpp): typing m_370 as SShip300 adds its destructor (a double free).
  - The two IMessenger declarations: unifying them changes Post's argument types.
  - CPCollisions' +0x4C read: the member is not identified.
  - Float members kept in int fields with a cast (wpn_Cannon's CAN_F / AIFight's AIG_F, cmdr_AIShip's m_n18C):
    the original's types are unknown and the int stores in the ctors must stay; unions are used where a float
    name is known (obj_Hydro, cmdr_AIShip::m_f188).
  - unit_Ship::m_n340's controller (class 0x2FF3EF98) is reached through sVirtual::Message: its class is not
    declared in this tree.
  Next: Menu, EnvSim, Mission.
- Menu, PeriscopeView.cpp: the raw reads and the CTubeState / CWeaponsView / CSubWeaponView views go. The TDC's
  fields by name (m_fObsBearing / Range / AoB, m_f70, m_fFireAngle; the 'not set' test keeps its int compare with
  -1e10f's bits), sUnitContact's m_pSubObj -> m_selTarget -> m_pObject, m_pDisplayInfo -> m_pPlatform -> m_fMast,
  m_samples[0].m_fSpeed, the sun's world.t[1], the camera's world. The 'weapons' view was the selection's
  unit_Submarine (CMisSelection::m_pView): its 'tubes' are the masts m_pParts (obj_Extensible, m_fB8 the raised
  fraction), the depth m_Frame.t[1] - m_f180. Line counts kept (#line). V1: codegen only (DrawTargetMarker:
  registers).
- Menu, UnitPicker.cpp: the sOrderCtl / IGameQuery views go (sController; CGame::m_cameraManager, Game.h
  included); the walk and pick filter read sObject::parent / visible / _unk_0xa0 / _unk_0xb1 and
  sGeometry::_unk_0xa5 / faces; GetUnitPendingOrder reads CViewUnit::m_cmd / m_64. FindOrderCtl and
  CUnitPicker::PickAt take / return sObject / sController (sh3.order updated). Open: Kernel's sObject +0xA0 (a
  controller list), +0xB1 (bit 0: hidden) and sGeometry +0xA5 are still unnamed. V1: PASS (rename only).
- Menu, RadioReports.cpp and Gui/Dials.cpp: CGameInfo::m_281830, CGameSim::m_time and m_player by name. V1: PASS.
- Menu, Menu.cpp: the SMenuSubV / SMenuLink / SMenuCount / SMenuRatio views are unit_Submarine (m_478.m_f8 / m_f4
  air pressure / max, m_pDecoys->m_nBolds, m_370.m_n20 / m_n24 motor modes, m_pRecs->m_pOwner vs m_300, the snorkel
  m_pParts[5]->m_fB4). V1: PASS.
- Menu, GunSight.cpp: the CGun / SGunAmmo view is wpn_Cannon (m_n138 pairs, vf35, m_n178 / m_n17C, m_f180 / m_f184, m_n1A0). V1: PASS.
- Menu, PeriscopePage.cpp's SPeriscopeViewP view goes (Periscope.h's CPeriscopeView has the members);
  RadioReports' SWeaponsV / STubeSetV / SRackV / SSlotV views are wpn_SubTorpedoSys (m_Banks, m_Pairs, m_pTubes).
  V1: codegen only (SendPatrolReport: registers / order in the vectorized count).
- Menu, Gui/Dials.cpp: the SDialsSubV / SDialsPropV views are unit_Submarine (m_pRecs[0/1] m_fOrder / m_fRate, m_v2A0,
  the rudder / diveplane wings' m_f20[0], m_Frame, m_358 / m_398 stores, m_370's motor modes, m_478.m_f8); SOwnContactV
  is sUnitContact::m_pInfo (its m_pPlatform read as the step table). A #line keeps the following numbering. V1: PASS.
  Open: RadioReports' CWeatherCtl view (EnvSim's SEnvMgr::GetWeather): SEnvMgr.h's GetMultiplayerMaster / IEnvMPSession
  view clashes with Multiplayer's declaration; with the EnvSim pass.
- Menu: UnitPicker.h's CViewUnit view is SH3Controllers' Focusable3DObj (class 0x367C55E0: m_nTooltip, m_Command,
  m_nParam, m_bAllowSelection, m_pLink, m_nCameras / m_pCameras, slot 16 HitTest, +0x2C target), also in
  SH3/Pages/PageExterior / PageInterior; sh3.order updated. NavMap reads m_player->world. V1: PASS (renames only).
- EnvSim/SEnvMgr.h's IEnvMPSession view and its GetMultiplayerMaster copy go: it includes SH3/MPMaster.h
  (IMultiplayerSession, the same GetMultiplayerMaster). With that, Menu/RadioReports' CWeatherCtl / IWeatherReport view
  is EnvSim::m_mgr (SEnvMgr::GetWeather, slot 5; ENVSIM_CLASSID). Menu has no views or raw reads left. V1: PASS.
- EnvSim: the game root's raw reads are CGameSim's members (Sim/SimScene.h): ShipWake (m_loader->root, m_water,
  m_water.m_sea m_heightScale / m_14 / m_18, m_water.geometry->vertices), Rain (m_820, m_sea.m_windSpeed / m_windDir),
  Flash (m_b4), CPEnvSim (m_time). Float.h's FloatWater / FloatWaterMesh views go: Float::m_pWater is a CWaterObject *
  and FloatGetHeight reads it. Headers with __LINE__ users keep their numbering with #line. V1: codegen only
  (Rain::Action: a just-stored float reused from its register instead of reloaded; ShipWake::Action: base / index
  registers swapped in addressing).
- EnvSim's Kernel reads: sCamera::scaleX / projX / projY / projZ / projZOffset (SEnvMgr, ShipWakeRender); sMaterial's
  +0x80 colour per stage (Moon, Sky, Sun, ShipWakeRender) through _unk_0x80, now also in Kernel.h's client view (it
  had padding there; one line, the numbering kept). SEnvMgr sets Clouds::m_n54 / Rain::m_n80. V1: PASS.
- EnvSim's GameEvents.h goes: its views were SH3Collisions' own types. VisualDamageManager is an IExplosive (was
  CGameEventListener; same 4 slots) registered with SH3ColManager's IHitListeners (MSG_GET_COLMGR, Register /
  Unregister); the hit is SRayHit (m_vDir, m_pObject, m_pSource); the emitter is sAmmoDamageInfo (m_fEF).
  envsim.json (dll_check, func_eq) renamed. V1: renames only (vftable symbols in the ctor / dtor / Clone; same
  bodies); the VS2022 image orders the COMDATs by name, so IExplosive::OnImpact now follows OnHit (placement only).
- EnvSim's FastGenView goes: GeneratorControl reads Particles' FastParticleGenerator (ParticleGeneratorBase's
  m_LifeScale .. m_OpacityScale, m_LocalWind, m_bStopped; m_Velocity); the include takes the duplicate
  FASTPARTICLEGENERATOR_CLASSID line. V1: codegen only (FastGenSpeedControl::Action: base / index swapped in one store).
- EnvSim's SEnvMgrNet.h views and ENV_AT / ENV_FOAM offset macros go (SEnvMgr.cpp): the waves' virtual Init through
  &CGameSim::m_water.m_sea (was IEnvWaveSurface); FastParticleGeneratorClass's Message(0, colour) (was IEnvFastGenClass
  'SetColor', slot 3 = sVirtual::Message); m_water.m_foam's CSeaFoam fields; m_units->m_pPlayers[i] CUnit m_dX / m_dZ;
  m_terrain's CTerrain sectors and std::multimap locations (CLocation::m_file; was EnvShipList / EnvShipMap, one walk
  for both compilers now). ENV_OBJROOT / ENV_OBJCTLS cast sObject's _unk_0xa4 / _unk_0xa0. V1: codegen only
  (SEnvMgr::Init: foam float copies by movss instead of mov; SEnvMgr::Animate: the player loop counts up and reads
  the slot twice, root (= m_pRoot) instead of a reload of m_pRoot: the same addresses and values).
- EnvSim's EnvColorSet has its 18 fields (from the property names; was char data[0x48]); the property table and
  SEnvMgr's GetColor / GetFloat calls give offsetof(EnvColorSet, ...). GetFloatAt / GetColorAt keep the read at a
  byte offset: that is the original's API (the offset is their argument). Clouds' CAM_F goes (sCamera projX ..
  projZOffset). EnvSim has no views or raw offset reads left. V1: PASS.
- Mission: MisContacts_views.h goes. SOwner is CGameSim::m_time (CContactsManager::m_pTime, a SYSTEMTIME; Game /
  PageMuseum pass &m_sim->m_time and &m_sim->controllers). SViewCtl is CZonesPropsData (ZONESPROPS_CLASSID): its
  m_pProps, the player boat's zones, is CMisSelection::m_pZones (was int m_00) and GetSelectionA's result; PageBarracks'
  SPlayerBoat / SBoatComp are CZonesProps / CZoneType (m_pTypes[comp].m_nHitPoints). MisTargeting's GameplaySettings
  +0x1C is m_bSwitch[7] (ManualTargetingSystem). sh3.order renamed (CMisSelection's entry was stale). V1: PASS (renames).
- Mission: MisUnits_views.h's SLogTarget is CUnitInstance (m_unit) and SKillerCtl is SH3Collisions' ColisionableObject
  (COLOBJECT_CLASSID, m_nAttacker). m_nAttacker is now unsigned short (a network ID; LastAttacker compares it with
  0xFFFF as the view did). V1: codegen only (ColisionableObject's two ctors and ApplyDamage: the -1 / 0xFFFF before a
  16-bit store by mov eax,0xFFFF instead of or eax,-1; the same bits stored).
- Mission: MisUnits_views.h's SGunSight / SGunTarget are SH3Sound's SonarCtl / SonarTarget (class 0x387fddf8, the
  boat's hydrophone): CGunTargeting::m_pSonar (was m_pSight), Turn (was 'SetElevation'), GetTargets, m_pBest->target
  (was m_pLocked->m_pObject), m_bOn (was m_bManned); the targets list's CListLink::m_pOwner. Mission's build.json gets
  /I ../Utils/ (ours: SonarCtl.h includes TRuntime.h through it); MisUnits.cpp includes SonarCtl.h itself (the views
  header is also read by game/ and sh3commands/). V1: PASS.
- Mission: with no views left, MisUnits_views.h is renamed MisUnitsHelpers.h (CMisUnitsConfig's inline time-window
  tests, GetWaypointCount, FindDamageController and the includes those TUs share); its seven includers follow. V1: PASS.
- Mission (MisFight_views.h, 1): CAlertTask::FollowCourse's SRouteOwner / SRouteUnit / SRouteWaypoint are
  CUnitInstance::m_unit, CUnit (CWaypointList::m_waypoints, m_nCurWaypoint) and CWaypoint (m_nJumpTo / m_nJumpChance).
  The ship controller's +0x130 reads are unit_Ship's SSimFound::m_p; SUnitDataView goes (+0x78 is CUnit::m_fHeading).
  CWeaponStations' m_n10 / m_n14 / m_n18 are m_pOwnUnit (CUnit *) / m_fUnitHeading / m_fObjHeading. V1: PASS.
- Mission (MisFight_views.h, 2): SGunCtl / SGunNode / SWeaponState go. The crews' guns are wpn_Cannon in
  SSimArmament::m_pWeapons (SSimAutoList, m_nC); SWeaponState is SWeaponSystem's m_fBusy / m_fAngle. wpn_Cannon's
  slots are named from that use: obj_Turret::CanBear (vf26), SetTargetPoint (vf29), SetAimOffset (vf30), OrderYaw /
  OrderPitch (vf31 / vf32: the view had these two names swapped, its calls were right), SelectAmmo (vf35), SetFuze (was
  SetTarget(float)), Fire (vf37); m_n16C also reads as float m_fRecoil (union). SH3Sim's callers, Menu's GunSight,
  SubCmd and sh3sim.json follow. V1: renames (same bodies) and codegen only (CGunCrewTask::DeckGunFire / AAGunFire:
  Fire's two float zeros stored by mov [esp] instead of push 0).
- Mission (MisFight_views.h, 3): EvaluateTarget / TrackTargets' SShipCtl / SShipData / SShipShape / SDeckObject /
  SRefNode(Ex) / SCtlList go. The units are unit_Ship: m_Frame.t (position), m_Frame.r.m[2][2] / m[0][2] (the hull's
  heading terms; the view called them length / beam), m_v124[0] / [2] and m_fLength / m_fBeam (the cover sizes), m_p
  (CUnit; m_eType was + 0x4C). Their object (target): geometry->bboxMin[1] / bboxMax[1], local.t[1], world.t. A
  submarine target's masts are unit_Submarine::m_pParts (obj_Extensible::GetHeight). The unit list is
  CSimController::Get44980 (slot 17; SSimAutoList, m_nC). V1: codegen only (EvaluateTarget: the dot product
  'along' adds its first two products in the other operand order; the same products and grouping).
- Mission (MisFight_views.h, 4): SContactUnitObj is cmdr_AIShip (a contact's CUnit::m_lTypeID; +0xF8 m_nF8, the ship it
  commands); SDeckGunObj is that unit_Ship (target, m_Frame, m_f180, m_fLength, m_Coef[0] / [1].m_f4); the deck gun
  aim's + 0x6C is sObject::world. SSimTerrain / TerrainRay.h go: CGameSim::m_818 is SH3ColManager, the ray test its
  slot 15 TerrainCollide with Kernel's sRayTracingParams (CrewAI and Sensors). V1: PASS.
- Mission (MisFight_views.h, 5): the deck gun's aim views are SH3Collisions' zones: SAimSweeper is IZonesSweep (the
  ZonesProps instance's MSG_ZP_GETSWEEP), SAimTarget is CZoneState (slot 0 GetType, m_pZone, m_fLevel; CGunCrewTask::
  m_pTargetObj is one), SAimInfoV is CZone (m_nType, slot 7 GetCenter, slot 8 GetHalfSize: the view's 'aim point' and
  'speed'). V1: PASS (FindSurfaceTarget / FindAirTarget renamed: they return CZoneState *; sh3.order follows).
- Mission (MisFight_views.h, 6): CCrewMsgHandler is SH3's SubCmd (CCrewAI::m_pHandler, Dispatch's handler; CrewAI's
  local SubCmd stub goes); its + 0x84 is SubCmd::m_sub (unit_Submarine). SCrewObj(Node) are its target (sObject:
  subObjects, _unk_0xa0). SHelm::SetRudder is unit_Ship's message 0 (Hydro.h: SetRudder(float), our name).
  CCrewAI::m_p128 is CUnitInstance *: SSensorRoot / SSideInfo are its m_unit's m_nSide, SAlarmSource / SDiveAlarm the
  m_unit's m_waypoints.m_size ('surfaced') / m_nCurWaypoint ('state'; also CAlertTask's 0xb4 reset). V1: Dispatch
  renamed (sh3.order follows); codegen only in CAttackTask::Turn (the angle pushed from its slot, not stored to
  [esp]; the same Message(0, angle, 0)).
- Mission (MisFight_views.h, 7): SDamageUnit / SCompartment / SCompDamageNode go. CAttackTask::CanAttack reads
  unit_Submarine (SubCmd::m_sub): the view's 'compartments' are the propellers (m_pRecs / m_nRecs, m_p10 their
  CSimRotAngle), its 'engines' the rudders (m_Rudders.m_pObjects, CSimRotLink), its 'flooding' the electric motors'
  per-propeller damage (m_370.m_pC, now float **), each damage CSimAttached::m_pA4. V1: PASS.
- Mission (MisFight_views.h, 8): the air logic's views are CMisUnitsConfig itself: SAirWatch's + 0x10 is m_pSimMan
  (was int m_n10; SAircraftView::GetVisibility is _SimMan::GetLight, slot 25), SAirBaseList's m_pDefault / m_pBases
  are m_pPlayerUnit / m_pPlayers (CUnit::m_nSide); IsAirWatchDark / GetAirBaseSide take CMisUnitsConfig * (sh3.order
  follows; VS2022 inlines both). SDetectorView is cmdr_AIHumanSub (m_Point.m_nC). MisFight_views.h has no views left
  (only includes). V1: PASS.
- Mission: MisFight_views.h renamed MisFightSim.h (the engine classes the combat TUs read). V1: PASS.
- SH3Controllers: CSensorData gets its header, SensorData.h (members, slots; SensorDataBase, SensorSector), for sh3.exe's
  sensor readers (Sensors' SSensorCtl and Mission's CWeaponCtl are views of it). Its constructors and destructor stay in
  SensorData.cpp as inline out-of-class definitions on their lines (__FILE__ / __LINE__ unchanged; #line). +0x80 / +0x94
  get float names (m_fHeight / m_fAboveWater, written by sh3.exe's controller). V1: PASS.
- Sensors: SSensorCtl / SAngleRange (Sensors.cpp) and the unused SSensor (Sensors.h) go: the sensors are CSensorData,
  with its property names (the view's MinRange = PreciseRange, Min/MaxTargetHeight = Min/MaxHeight, Min/MaxHeight =
  Min/MaxSensorHeight, AspectFactor = Surface, NoiseFactor = RPMDetLevel, Power = SweepArc, SweepArc = ProbInsideArc,
  SweepSpeed = TotalArc, the bearing / aspect arcs = the Bearing / Elevation sectors) and slots (Rotate, GetSweep,
  InBearing, RotateToTarget, UpdateObject). V1: PASS.
- Mission: the crew's 'weapon' views are the boat's sensors. CWeaponCtl is CSensorData (m_flags / m_nKind = the type
  mask m_nSensorType: 2 radar, 4 sonar, 8 hydrophone; m_bManned = m_b4C; Min/MaxElevation = Min/MaxHeight; Ballistic =
  Surface; Rate = SweepPeriod; MuzzleSpeed = SweepArc; Elevation = m_fHeight; status = m_nFlags; the 'elevation' /
  'bearing' arcs = the Bearing / Elevation sectors; slots Rotate, GetSweep, GetAngle, SetAngle, InBearing, SetTarget,
  SetFlags). SWeaponSystem / SWeaponStations / SWeaponSlot are Sensors' CSensorsCtl (m_sensors, m_bSensorActive,
  m_fEfficiency, m_fDamage: its +0x22c, was the misnamed m_fMaxRange); GetWeapon / IsManned are StationSensor /
  IsStationManned (MisFight.h). CTurretCtl is SH3Controllers' CRadarView (0xb16688c7: NextRange, AddContact, SetMode,
  SetFont (CWeaponStations::m_n24 holds the font), InRange, m_nRange). So CWeaponStations is the radar station and
  CGunTargeting the hydrophone / sonar station (class names kept for now). V1: EvaluateTarget renamed (sh3.order,
  also TrackTargets); codegen only: GetTurretBearing (InRange's int tested as eax, not al; the slot called directly),
  Aim / CManGunsTask::OnMessage (base / index registers swapped).
- Mission: CWeaponStations / CGunTargeting renamed CRadarStation / CSonarStation (RadarStation.h / SonarStation.h),
  with their methods (FindRadar, IsRadarOn, ToggleRadar, IsAutoSweep, ToggleAutoSweep, NextRadarRange, GetRadarRange,
  GetRadarBearing, GetNearestContactRange, SetRadarActive, IsRadarUsable, ScanContacts, DetectContact, Operate;
  IsHydrophoneOn, IsSonarOn, FindSensors, SetHydrophoneTurn, IsHydrophoneDamaged, GetHydrophoneBearing,
  SetHydrophoneTarget, TurnHydrophone) and members (m_pSensors, m_pScreen, m_pFont (IRadarFont*), m_nRadar, m_fNearest,
  m_bAutoSweep, m_bStarted; m_nHydrophone, m_nSonar, m_fTurn, m_fSweepPeriod); CSubTargeting::m_pRadarStation /
  m_pSonarStation; PagesF_ext.h's raw +0x20 read is SonarStation() = g_pSubWeapon->m_pSonarStation. sh3.order
  follows. V1: renames only (every renamed body and every caller identical but for the names).
- Mission: MisFight.h's air-strike views removed (line for line): SAirStrikeState is CMisUnitsConfig (its +24 named
  m_nAirTimer, was m_n24; UpdateAirStrikes' s = this; InMissionWindow / AirStrikeFoldPin take it), SStrikeBase /
  SStrikeTarget are CUnit, SAirSquadron is SimData's CAirSquadron (moved from Equipment.cpp into SimData.h, its dtor
  inline out of class in Equipment.cpp; m_pDef = m_pPlatform), the unused SCrewUnit dropped. The CP hooks' squadron
  plane count is long* (CamClamp, CamStrikeStepOf, camPlanes, the test). V1: renames only (the two CP hooks, the
  TVector<CAirSquadron*> dtor); all images compare OK (SIMDATA unchanged).
- Mission raw offset reads (CrewAI, MisSelection, MisTDC, MisTargeting, MisUnits): the contact's +0x38 =
  m_samples[0].m_pos; the AA gun's +0x14c / +0x1a0 / +0x1c4 / +0x178 = wpn_Cannon m_n138[5] (AA rounds) / m_n1A0 /
  m_fFuze (new union over m_n1C4) / m_n178; the ship's +0xb0 = m_Frame.t; g_pSim+0x82c = m_time; SelEntry's obj+0x20 =
  &obj->subObjects; the aim point's +0x6c = world; FindTubeSystem's +0x2c = sObject::parent; the sensor's +0xf4 =
  unit_Ship::m_vV (MisUnits.cpp includes Hydro.h, #line kept). CSubTargeting's mission / terrain are typed
  (CMisUnitsConfig*, CTerrain*); its sh3.order line had a stale older signature and now names the real ctor;
  m_n18 = m_nDestroyed = m_pMission->m_destroyed.m_nCount. V1: PASS.
- Mission: MisNet's id views removed: SNetEntity / S3DInstance / SNetGroup / SNetEvent (MisNet.h) and SSimUnit /
  SSimEvent (MisNet.cpp) are SimData's CUnit, CUnitGroup, CEvent, CRandomUnitGroup / CRandomUnitGroupInst; the net id
  is CMissObjID::m_ID. The messages' Init take those classes (sh3.order follows, 7 renames). Findings: the '3D data'
  C3DUnitsDataMsg replicates is CUnit::m_nCurWaypoint (+0x34); CRemove3DInstMsg's 'class' / 'flags' are the unit's
  m_fHeading / m_fSpeed (unions over m_n50 / m_n54, serialized as ints as before) and its 'type' is m_nWaypoint; the
  event times are the m_dReportTimer of the CUnit / CRandomUnitGroupInst; CEventsStateISMsg's flags are bool
  m_bFired / m_bDone as CEvent's (serialized through (unsigned char*)). V1: PASS.
- Mission: SMissionLogicState (MisNet.h) is CMisUnitsConfig. CMissLogicSaveMsg's 'state', 'score', 'date', 'time',
  'elapsed' and 'counters' are its m_b30 / m_bGridReached / m_bGridDone, m_fTimeInGrid, m_fLogicTimer, m_n20, m_d28 and
  m_nReportTime .. m_fFriendlyOdds (+0x34..+0x60); the message keeps the ints Serialize writes in unions (m_n2c, m_n30,
  m_n40[12]); the four logs are m_log0..3 (.clg, .rms, .rmr, .crp, now noted in MisUnitsConfig.h). V1 codegen only:
  OnSend / OnReceive copy the twelve fields one by one where VS2022 had made the array copy a loop (same moves).
- Mission / Sensors: UnitEntry.h deleted and PlayerBoatCtl.h's SSceneEntry removed. The player boat's lists are
  SSimAutoList: slot 17 (Get44980) the floating units (m_nC their controller), slot 20 (Get45988) the commanders
  (m_nC the cmdr_AIUnit); SUnitEntryObj is cmdr_AIUnit (+84 m_pMotion = m_Link.m_pTarget, the unit's controller;
  +a4 m_pUnit = m_pRecord); SUnitMotion's +f4 heading is the controller's CSimUnitBase::m_vV. MisTargeting and
  Sensors include AICmdr.h. V1: PASS.
- Mission / Sensors: MisSelection.h's aim-point views and Sensors' SRangeInst / SRangeData removed: an object's aim
  points are its damage zones. SelPointSet / SRangeInst = SH3Collisions' CZonesCtrl (ZONES_CLASSID; GetPointCount /
  IsActive = GetZoneCount, m_points / m_pData = m_pStates), SelPoint = CZoneState (GetInfo = GetType, m_pShape =
  m_pZone), SelShape::GetOffset = CZone::GetCenter, SelPointInfo = CZoneType (selectable = m_bCritical, the part id =
  m_nCategory); the sensors' per-object 'range' (CSensorsCtl::m_fDamage) is the first zone's damage m_fLevel.
  sh3.order's stale Selection_AddPoints line names the real function. V1: one function's label only:
  SetSoundVariant writes the same s_name address, but two SoundSM.obj globals (g_SoundSMRegister and the
  FixCrewSoundVariant6 switch) swapped places, so the nearest-symbol label differs (slot-only).
- Mission: MissionGenerator.h's views removed: SRndGroupDef / SRndUnitDef / SRndGroupInst = SimData's
  CRandomUnitGroup (leader index = m_nCommandEntry, m_insts = m_instances) / CRandomUnit (m_szOrigin, m_szClass,
  m_nSpawnChance) / CRandomUnitGroupInst; SUnitRoute = CUnit (the waypoints CWaypointList::m_waypoints); SZoneDef =
  CAirGroup (the zone radius is m_fMaxRadius, km); SRosterEntry = CClassRoster (m_nAppearanceDate /
  m_nDisappearanceDate); SimSides / SimPlatforms = &CSimData::m_sides / m_platforms. V1: renames only (IsInsideZone,
  sh3.order; three TVector dtors, paired with --pair). V1 flags IsInsideZone's unwind map because it looks the
  renamed function up under its new name in the old image; its unwind table and funcinfo bytes are identical.
- Mission: the last small views: MisTDC's STdcContact = sUnitContact (Observe reads m_samples[0]'s m_pos /
  m_fHeading / m_fSpeed); MisUnitsConfig.h's unused SFlotilla / SConfigItem dropped; MisUnitsConfig.cpp's SFlotillaSkin =
  SimData's CEquipment (CCargoList's entries: the emblem texture m_szLinkName, its index m_nCargoType); MisEvTrigObj.h's
  SUnitKilledEvent = CDestroyedUnit (its 'group' is the unit's class name m_pszClass, its 'class' m_eType: the group
  triggers / objectives compare class names). #line kept where a view's lines went. V1: PASS (renames: Observe and
  the five kill-event functions, sh3.order; ResolveKillEvent's order line too, it is inlined in this build).
- Mission (UnitUtils.cpp) and callers: the SUnitSim view is SH3Sim's unit_Ship: GetUnitHeading reads SSimFound::m_p's
  m_fHeading, GetSpeedKnots m_v2A0.v[2], GetUnitDepth m_Frame.t[1] - m_f180; the 'components' (SCompNode / CComponent)
  are SSimArmament::m_pWeapons' wpn_Cannons (m_n134 0 deck / 1 AA, m_n130 bit 0 via vf28). GetValue318 / GetValue388
  are GetDieselMaxSpeed(unit_Ship*) (m_nRecs x m_300.m_f18) / GetMotorMaxSpeed(unit_Submarine*) (m_nRecs x
  m_370.m_f18); CSensorsCtl::m_fFatigue = m_fOwnMaxSpeed. The local prototypes take class unit_Ship* (line for line);
  PageBarracks_ext.h's CareerUnitB returns unit_Ship* (its career +0x281830 read stays for the Pages step). V1: PASS
  (renames, sh3.order; the two renamed functions paired with --pair).
- Mission: UnitUtils.cpp's SStepTable is SimData's CSubmarine (FindStep(float, CSubmarine*); Dials.cpp passes the
  own platform): the steps are m_afEngine[0..8], the step below m_afEngine[i - 1], for step 0 the float before the
  table, m_fTorpLaunchMaxDepth, as the original reads it. V1: PASS (rename, sh3.order). Kept: CampaignRadioMessages'
  SRadioKey, a local message-shaped key (no foreign object; CCampaignRadioMsg itself would add its ctor / dtor), and
  MisUnitsConfig.h's _p2c2d, the class's own padding.
- Cross-module: class_dups.py now lists 4 classes, of which Hsie / Stiebler are nested structs of two different
  outer structs (CommunityPatchOptions / CommunityPatchState), not duplicates. IMessenger: the client view with
  placeholder slots (vf00 .. vf16) is gone; IMessageNet.h includes IMessengerDll.h for the DLL and its clients, and
  INetTransport moved there from MessageNet's private Messenger.h (SetTransport / GetTransport take it).
  Multiplayer's IMessengerStats view and its SNetStats copy are dropped. Callers use Update / Reset /
  SetIDManager / SetTransport / GetTransport / GetStat. The recorder (CReplayMux) and the client callback are passed
  as INetTransport by a cast: CReplayMux has the transport's slots (GetTime, Post = Send, Read = Receive) but its own
  types, so deriving it is left for later. TListNode, guarded copies in ColisionableObject.h / SH3ZonesCtrl.h /
  StaticObject.h, is in SH3Collisions/ListNode.h. V1, accepted (codegen only; 62 functions in EnvSim, Multiplayer,
  SH3Collisions, SH3Sim, sh3.exe): Post's delay is a float, so its 0 is pushed as push ecx / mov [esp], 0 (the
  same bits) and some functions schedule, tail-merge or align around it differently. No caller reads Post's or
  CancelMessage's result (now bool).
- SH3 Pages (PageRecognitionManual): its views are SimData's CSimData (the merchants m_platforms.m_sea, the
  nations m_roster.m_countries: CCountry m_szName / m_rosters, CClassRoster m_eType / m_pPlatform), Mission's
  sUnitContact (m_pDisplayInfo->m_pPlatform, m_kind, m_pUnit's CUnit::m_pszCountry), CSubTargeting::m_pSelection
  and SH3Collisions' CZonesProps (m_148: FindCompartment / GetCompartmentName); the raw reads are menubase's
  MenuStatBmpArray m_current / m_focusable, MenuCheckBox m_checked, sRefTarget name and CGameSim's subObjects.
  V1: PASS (renames). sh3.order: this block's five lines still had an older SUnitDesc signature; now the
  current names (3,347 order lines in all name no symbol of this build: inlined, folded or never emitted).
- SH3 Pages (PageBarracks, the career): the 'crew name tables' are CGameInfo's head sets m_headSets[0] officers /
  [1] crew (SHeadSet: m_nNations, m_nHeadTga, m_nTga[0]); the 'name pools' (+0x1cc294 / +0x1cc660, PAD there
  until now) are its new SHeadPool m_usedHeads[2] (m_nation / m_head / m_n; [0] the crew, [1] the recruits; the
  ctor's m_1cc65c / m_1cca28 are their m_n). The functions are FillHeadPool / RemoveUsedHeads / BuildHeadPool /
  PickCrewHead / AddUsedHead (names invented, were ...Name...). PB_CAREER is gone: m_colors, m_flags1da43c,
  m_compCrew; also m_side = the player unit's CUnit::m_nSide, CareerUnitB = (unit_Ship*)m_281830 (its first
  propeller's engine m_pRecs[0].m_pOwner against m_300), GetSelectionB's unit_Submarine::m_f348,
  CMisUnitsConfig::m_nCampaignDay / m_destroyed.m_nUnits[1/2], CPageEventCamera::m_127 (CPageBarracks::m_27f8
  keeps it: bool now, a char made the copy normalise). V1: PASS (the four renamed functions paired; sh3.order).
- SH3 Pages (PageBarracks, UpdateCrew's views): the damage controller is the player's unit_Ship (m_288c, typed;
  was SBkDamageCtl), its 'damage records' SSimArmament::m_pWeapons' wpn_Cannons (m_n134, CSimAttached m_pA4 /
  m_pA8, sController::target), UpdateItem takes CSimAttached* (was CBarracksItem); the zone nodes are Mission's
  SelNodes (m_pOwner, m_pPoint) and the zones SH3Collisions' CZoneStates (m_pLinks / m_nLinks, m_pZone->m_nType,
  m_fLevel / m_fFlood / m_fWater, GetType()->m_fCriticFlotation, GetTimeToSink). The crew bars (CBarracksBar,
  SBarracksCountBar) are CMenuProgressBars (m_value, the full colour m_rgb[1]). V1, accepted (codegen only):
  UpdateCrew pushes CZoneState::SetDamage's float delay 0 as push ecx / mov [esp], 0; PageBarracks.obj's .bss
  statics and string literals are emitted in another order (the new includes).
- SH3 Pages (PageBarracks, the page's own offsets): PB_AT and the local m_388..m_398 macros are gone; the uses go
  through the declared members (m_1160 MenuStatBmpArray*, m_1168 / m_116c CMenuProgressBar*, m_265c, m_2810[],
  m_282c[], m_13dc[] / m_13e8[], the bool arrays m_329c .. m_32cc) and new ones from the pads: m_1208[9] (the
  qualification icons), m_fHammer / m_n2c34 (a union: the reset stores an int 0), m_36dc[44] (each item's
  category); m_13f8 / m_13fc / m_1400 are m_13f8[3]. V1: PASS (no function changed).
- SH3 Pages (PageUboat): the CUboatCareer view is CGameInfo: m_coningTypes (m_idx, m_subNb, m_subs[k].m_type /
  m_version, m_renown; was m_boatDefs), m_torpedoTypes (m_idx, m_renown), m_ammoTypes (m_idx, m_renown; was m_gunDefs
  and the m_gunInfo overlay), m_special[2].m_renown[0] (the emblem's cost), m_gunCfg[0].m_daysSpent (a raw read), and
  new in gameinfo.h: m_savedBoatType (was m_1fea04) and m_typeList[20] (was PAD). The CTorpPage view and the local
  one-method CPageTorpedo are PageTorpedo.h's CPageTorpedo (m_28[39] slot frames: tubes 0.., room 12.., aft 35..;
  m_258 / m_2c4 / m_2f4 / m_350 / m_368 / m_704 / m_708 / m_8f0). V1: PASS (no function changed).
- SH3 Pages (PageLayout): the crew groups (SCrewNodeL / CUnitsCfgL) are CMisUnitsConfig::m_log3's CLogText entries
  (m_nC lines, m_pszText, m_nCateg the order id, m_nTime; the view's Next is CrewLogNext); the crew bar's scroll
  (SCrewScrollL) a MenuSlider (the game's menu_1024_768.ini: 0x3F040003 'MsgSlider', Type 1034 Slider); the crew menu's
  unit (SLayoutUnit) the sUnitContact MisCmd sends (m_type, m_bRemoved); SLayoutRange::GetMax (0x47b640) is sh3.exe's
  copy of SH3Sim's CAIPoint::MaxRate, now defined as that member, on cmdr_AIHumanSub::m_Point (+0x1e4 =
  m_Point.m_Link.m_pTarget); the raw reads CGameSim m_units / m_gameInfo / m_time, the own contact's
  m_samples[0].m_pos.m_dX and a menu item's name. ITimeComprL is ITimeComprManager: its IsLimited stays int (the
  original Utils.dll sets eax to 0 / 1: fld / fcomp / mov eax, 1), so the layout tests eax where sh3.exe tested al.
  V1, accepted (codegen only): that test eax for test al in Update47c380; GetMax paired with MaxRate; renames.
- SH3 Pages (CampaignUtils): the boat view (CBoatU) is the player's unit_Submarine (m_398 battery capacity / charge,
  m_300 engine power / max speed / drag, m_Coef[0].m_f10; Sim/Hydro.h's SShip300::m_n1C gains the float m_fDrag);
  the objectives views (CObjectivesZ / CObjGroupZ / CObjUnitZ, PagesD_ext.h's CBaseUnitD) are SimData's CMission /
  CUnitGroup / CUnit: FindNearbyBase(CUnit*, CMission*, ...) returns the CUnit (PageFinal, SoundSM). V1: PASS (rename only).
- SH3 Pages (PageGame): IIDManagerG is MessageNet's IIDManager (SetLocalWorld = SetCrtWorld); IConnectionG / IBarriersG /
  IBarrierG / IPlayerNamesG are Multiplayer/Client.h's IClientConnection / IClientBarriers / IClientPlayers (Set / Enter =
  SetBarrier, IsSet / Wait = IsBarrierSet, GetPlayer = FindPlayerBySlot, GetLocalWorld = GetMasterSlot), SPlayerNameG
  SPlayerId; SUnitInfoG is CUnit (m_nCommander); SUnitCtlListG CSimController (Get44980 / Get44984), SUnitNodeG
  SSimAutoList (Sim.h: m_nC gains the alias m_pCtl), a torpedo's +0x84 CSimAmmo::m_Link.m_pTarget; CGameCameraG's slot 17
  is sCamera::SetActive; the raw reads sRefTarget subObjects / controllers, sObject _unk_0xa0, CGameSim m_loader->World(),
  CTerrain::m_maps, MenuCmd::m_page. CrewData.h is left for C6 (the overlay). V1: PASS (DrawPlayerName renamed only).
- SH3 Pages (PageFinal): CMissionObjectivesD / CObjectiveD are CGameSim::m_mission (SimData CMission: m_bMultiplayer,
  m_objectives) and CObjective. The view's m_state is m_nType (0 primary, 1 secondary: the two result columns), its
  m_result m_nState (string 0x243 + n). CMissionStateF is CMisUnitsConfig (m_nDate / m_nTime, the campaign day,
  m_n78 crew grades, m_pPlayerUnit, m_log0, m_destroyed tonnage / units). #line after the removed views. V1: PASS.
- SH3 Pages (PageTorpedo_ext.h): CPage3f is CPageLayout, whose declaration moved from PageLayout.cpp to the new
  SH3/Pages/PageLayout.h (#line after it; the alignment pad _pad_64e dropped). CTorpRoom is the player's wpn_SubTorpedoSys:
  CTorpTube STorpTube (m_pTorpedo, m_vPos[2], m_fLoad, m_bLoading), CTorpGroup STorpBank (m_n0, m_ppSlots, m_fLoadTime,
  m_fTransferTime, m_p14), CTorpRack STorpPair (Sim/SubTorpedoSys.h: m_p4 / m_p8 gain the aliases m_ppTypes /
  m_pfProgress), m_50 CSimController::m_bMaster; its slots keep the vfNN names (vf26 / 27 / 29 / 30 / 31: renamed in C9,
  with SH3Sim's dll_check data). CTorpSlotInfo is amun_Torpedo (m_nType). V1: PASS (SetSlotText / UpdateSlot renamed).
- SH3 Pages (PageMissionOrder): SMissionStateMO is CMisUnitsConfig (m_pszPatrolArea, m_bGridReached / m_bGridDone),
  SObjectivesMO / SObjectiveMO CMission::m_objectives / CObjective (m_szName, m_nType, m_nState); the raw reads
  m_units + 0x27e8 (m_log3) and m_mission + 0x27f4 (m_objectives.m_size). V1: PASS (no function changed).
- SH3 Pages (CareerUtils): CSimUnitU is the player unit's Kernel sObject: IsCampaignOver tests geometry->bboxMax[1] +
  world.t[1] (the top of its box above 0.1); the radio log raw reads m_units + 0x27d8 are CMisUnitsConfig::m_log2.
  Line-for-line (#line 18 / 94). V1: PASS (no function changed).
- SH3 Pages (PageInterior): ITextureF's slot 10 is sRefTarget::DeleteMe; the raw reads sGeometry::materials,
  sTexture::dataFormat (Kernel.h: the client view names dataFormat / texFormat instead of _pad_0x40), sMaterial +0x4c
  (Kernel.h: _unk_0x4c, the screen material's 0.5), CGameSim::m_conningTower, the finder's Focusable3DObj::m_Command.
  Line-for-line after #line 12. V1, accepted (codegen only): SetupScreen's strcpy store [eax+ebx-1] for [ebx+eax-1].
- SH3 Pages (PagesI_ext.h / PageMuseum): CareerI / CareerFiles read CGameSim::m_gameInfo; SMuseumSide is SimData's
  CCountry (m_szName), SMuseumList its m_rosters[k] TVector, SMuseumUnit CClassRoster (m_szClassName, m_eType,
  m_nAppearanceDate, m_pPlatform->m_szFile); CMuseumCamera's slot 17 is sCamera::SetActive, IMuseumUnitSink
  CMisUnitsConfig::ResetUnitObject. V1, accepted (codegen only): PageLoadCareer UpdateInfo's two addressing modes
  [ecx+eax+...] for [eax+ecx+...].
- SH3 Pages (PageTorpedo.h): the alignment pads _pad_e9 / _pad_ee (CTorpedoNet) and _pad_6f5 / _pad_701 / _pad_70d
  (CPageTorpedo) dropped (the compiler's own padding: same offsets); CPageTorpedo's unknown +0x84c..+0x8c0 stays.
  V1: PASS (no function changed).
- SH3 (Game.cpp): the local CCrewFigure is game/ConfigureMan.h's (m_34 = m_index); CMenuMovieFields /
  CMenuProgressBarFields are Pages/MenuMovie.h's CMenuMovie / CMenuProgressBar (m_rgb[2][3]); the raw reads
  m_sim->subObjects and GameplaySettings::m_bSwitch[14] (NoStabilizeView). Line-for-line after #line 26. V1: PASS.
- SH3 Pages (PageDeckgun): the gun's +0x2c is sController::target, its +0xfc obj_Turret::m_Pitch.m_f14 (read as int bits,
  as the original), CGameSim + 0x80c m_sun (+0x94 world.t[1]). Left for the camera pass: FindTaggedObject's +0x40
  (CCamUserData::m_nCamera; camera/GameCameras.h needs the camera project's include paths) and SGunViewPart (the
  0xce48e005 argument: camera's file-local sActivateParams has one bool where the page sets three). V1: PASS.
- SH3 Pages (PageShell): CShellController is SH3Controllers' CShellUserData (m_nGunPos); CShellRoom is the player's
  unit_Ship (CPageShell::m_284 typed unit_Ship*), CShellGunNode its m_pWeapons SSimAutoList, CShellGun wpn_Cannon
  (target = the model; AP / HE / AA / SS rounds m_n138[1 / 3 / 5 / 7]); CPageShell::m_288 is [6] (indexed 0..5; the
  old [4] + _pad_2d8). V1: PASS (no function changed).
- SH3 Pages (PagesK_ext.h): CEffectsSimK is CGameSim (m_900, m_postEffect); CEffectEmitterK SH3Collisions'
  sAmmoDamageInfo (slot 9 GetDamage, m_fMaxRadius); SSaveArgsK Multiplayer's SSavePaths, moved to the new
  Multiplayer/SavePaths.h (Pages.h includes it, same line count); CMisUnitsConfigK CMisUnitsConfig::m_net (SNetSlots).
  Next: IGameEventSourceK / game's CGameEventListener are SH3Collisions' IHitListeners / IExplosive (one class, two
  declarations). V1, accepted (codegen only): CPageEffects::OnEvent passes GetDamage's float 0 armour by sub esp / mov
  instead of push 0.
- Listener: game's CGameEventListener is SH3Collisions' IExplosive (one class, two declarations). New
  SH3Collisions/Explosive.h holds IExplosive and IHitListeners (ColisionableObject.h includes it, same line count);
  game/GameEventListener.h deleted. CGameInfo / CPageEffects: OnEvent / OnEvent2 / OnEvent3 -> OnHit(SRayHit*) /
  OnCollision / OnImpact; IGameEventSource(K) -> IHitListeners (Register / Unregister). The event views go:
  SGameEvent(K) is SRayHit (m_vPoint, m_pSource, m_pBody = obj_Hydro, whose SSimFound::m_p is the CUnit with
  m_nSide). Left: SEventTarget, the source object's +0xa0 / +0x100 / +0x104 (class not identified). sh3.order: the
  10 renames and the two vtables (same addresses). V1: PASS with the renames paired.
- MenuMovie: CMovieTexView is movietex.act's movietex (m_pszFileName, m_nFPS, m_nPlayMode, m_nAlphaMode, m_nHeight,
  m_nAlpha, m_bSkipFrames); CLogMessage is Mission's CLogText (next, m_nC, IsKindOf, m_pszText, m_pszTitle). The log
  pages' int fields holding the first entry are CLogText* (CPageCaptainLog::m_log, CPageAcademy::m_log). Raw reads:
  PageRadioMessages' Log(offset) takes a CMisUnitsConfig log member (m_log1 / m_log2), PageCaptainLog's MissionLogCL
  is &m_units->m_log0. SQuad (MenuMovie.cpp) is the TU's own struct of four sPoints, kept. V1: PASS (5 renames by
  parameter type, in sh3.order).
- PagesF_ext.h: ICameraManagerF was Game.h's ICameraManager (PageBinocular / PageExterior call
  g_pGame->m_cameraManager->Query directly); sUnitContactF's +0x64 is g_pOwnContact->m_samples[0].m_fHeading.
  PageAttackMap's marker +0x128 is MenuStatBmpArray::m_angle (the item is checked IsKindOf(0x407) first).
  V1: PASS (no function changed).
- SH3 Pages raw reads: the fore page's title bar (+0x108 / +0x10c of page 0x62000000) is CPageFore::m_title /
  m_scroll (PagesE_ext.h SHOW_GAME_TITLE, PageMain, PageSelMission, PageSetPlayerName, PageSettings, PageSettingsMenu,
  PageCareerNew; PagesC_ext.h's PageItem108 is ForeTitle); CareerC / PageSettings' 0x83c is m_gameInfo; CGameInfo
  m_1d9e40 (PageLoadCareer) and m_crtPort (PageLogs); CMission::m_bMultiplayer (PageConsole); PatrolLog is
  CMisUnitsConfig::m_log3. V1: PASS (no function changed).
- Utils GameplaySettings +0x88..0x98 (four ints and a bool as Init clears them) is bool m_bLocked[17], the lock flag
  of each realism switch: a union in Utils/GameplaySettings.h keeps Init's stores. PagesC_ext.h's GameplaySettingsC
  view goes (PageGameplaySettings uses GetGameplaySettings()->m_bSwitch / m_bLocked); PageVideosettings' +0x30 / +0x94
  are m_bSwitch[12] / m_bLocked[12] (NoEventCamera). CSimUnitC (PageEventCamera) is sObject, its +0x94 world.t[1].
  V1, accepted (codegen only): CPageGameplaySettings::UpdateChecks addresses m_bSwitch[i] with base and index
  registers swapped.
- PagesG_ext.h's slot views go: CGameVirtG is CGame (LeaveGame, virtual in Game.h), CGameSimVirtG's slot 9 is
  CGameSim::Action (called with 0), INetReadyG is Multiplayer's IClientConnection (slot 5 IsJoined). PageNetFinal's
  ColisionableObject +0xb8 is m_fMaxHitPoints (the remaining hit points). V1, accepted (codegen only):
  CPageNetFinal::ResetAlpha passes Action's float 0 by push ecx / mov [esp], 0 instead of push 0.
- PagesM_ext.h's mission-state views go: CMissionStateM is CMisUnitsConfig (m_pPlayerUnit, m_pPlayers,
  m_playerSettings (CIniFile: the slot is active when its file name is set; GetString is GetPrivateProfileString),
  m_playerDestroyed); CSunkUnitM is CDestroyedUnit (its m_count is m_nTonnage, m_1c m_nSide); CSideInfoM is CUnit
  (m_nSide). PageNetResults, PageNetClassament, UnitRenown.h. V1: PASS (GetSideText renamed by parameter type).
- PageNetSession's interface views go: INetGameS and ISavePrompt are Multiplayer's IClientPlayers (GetMasterId,
  IsMaster, GetSession, Kick; ISavePrompt::IsDirty was IsMaster), INetSyncS is IClientConnection (StartGame,
  SetChanged, and slot 10 GetTimeMs, called for nothing), CNetGameInfoS is CSessionDesc (m_nState), IMessengerS is
  MessageNet's IMessenger (Update), IMasterInstS is the Master instance's sRefTarget::Action. Left: the file's
  CNetChat view (Menu/ListModelCtl_ext.h's CNetChat has another layout) and CMissionEntry. V1: PASS.
- Control and unit raw reads: PageCareerMain's edit box +0x108 / +0x110 are MenuEditBox::m_maxLen / m_110;
  PageNetSync's submarine +0x180 / +0xb4 are obj_Hydro::m_f180 (gc_height) and m_Frame.t[1]; PageNavalAcademy's
  page +0x32c is CPageAcademy::m_32c and its +0x3c the MenuText base (SetText); CPageNavalAcademy's end pad dropped.
  V1: PASS (no function changed).
- PageUboatAces' SAcesUA view (CGameInfo +0x1da48c) goes: AcesUA() returns the CGameInfo (m_aceName, m_aceNbVal,
  m_aceDate, m_aceMonth, m_aceDay, m_aceTonnage). V1: PASS (no function changed).
- Alignment pads dropped (13; each a 2- or 3-byte pad in front of an aligned member): Game.h, PageAcademy.h,
  PageBarracks.h (8), PageCareerMain.h, PageSaveInGame.h, PageSetPlayerName.h. V1: PASS (no function changed).
- The audio knobs (0x6d010001..) and GroupComStatus' busy spinner (0x3c000001) are "Stat bmp array" items
  (Type=1031 in the vanilla menu_1024_768.ini): their +0x128 is MenuStatBmpArray::m_angle (PageAudioSettings.h's
  MenuKnob view goes). PageLoadInMission's SLoadArgsLM is SSavePaths; PageNetSync_ext.h's INetPlayersS /
  CNetPlayerName are IClientPlayers::FindPlayerBySlot / SPlayerId::m_Name. V1: PASS (no function changed).
- Game.h's CGameI (a second declaration of CGame) goes: its three members are CGame::InitTorpedoRoom,
  ResetTorpedoDrag and InitShellGuns (were GetObj40000000_40c4b0 / _40abb0 / GetObj01000000_411190; PagesI_ext.h's
  GameI() goes). sh3.order renamed. V1: PASS with the renames paired.
- game/'s views of the player boat go (gameinfo_types.h / gameinfo_decls.h; users gameinfo.cpp, SoundSM, RadioReports,
  CPHsieCrew, CPHsieRadio, CPStieblerCmd, CPStieblerSim): CPlayerUnit is the player's sObject (SDepthInfo m_74 / m_depth
  = geometry->bboxMin[1] / bboxMax[1], m_94 / m_pos = world.t, m_pModel = the render controller list _unk_0xa0) and,
  found as sub-object 0x2e7a6593, unit_Submarine (CGameInfo::m_281830 is now unit_Submarine*; SDamageCtl's m_parent /
  m_unit are target / SSimFound::m_p). Its "damage" list is SSimArmament::m_pWeapons: SDamageRec is wpn_Cannon (m_134
  m_n134 the gun type, m_13c..m_154 the rounds m_n138[1,3,5,7], m_pDamage m_pA4), and the "flood" holder is the torpedo
  system (m_comp[k] = m_pWeapons->m_Banks[k]: m_n0 / m_ppSlots). So CGameInfo::CountDamage counts deck-gun rounds and
  loaded torpedo slots (name kept; C9). SHullInfo is ColisionableObject (m_fHitPoints, m_fMaxHitPoints the remaining
  points, m_nDamageType); SZoneNode / SDamageZone / SZoneType are SelNode / CZoneState / CZone. V1: PASS except the
  accepted order-only difference: SoundSM's g_SoundSMRegister and s_stabSw_FixCrewSoundVariant6 trade places in .data
  (SetSoundVariant's instructions keep their bytes; only the nearest symbol label changes). CP PlayerHull renamed by
  return type (not in sh3.order).
- GameInfoSensor_decls.h: CUnitObj (a CGameInfoTorpedo's target) is SH3Sim's amun_Torpedo / CSimController (m_net is
  m_pNet, m_a0 m_pA0 (its pointee, a block of unknown type, stays the small view STorpA0), m_range m_fF8 - so the
  "target range" is that field, named a timer in Torpedo.h: to settle in C9); CUnitNet is CSimNetCtl (m_model is
  m_pCtl, tested IsKindOf(SIMAMMO_CLASSID)). CDetection / CSensorsObj stay for the Sensors pass. V1: PASS.
- gameinfo_decls.h's SEventTarget (the hit source in CGameInfo::OnHit) is amun_Torpedo: m_a0 = m_pA0, m_100 / m_104 =
  m_vFC[1] (range) / m_vFC[2] (distance run): a torpedo hit before the end of its run counts. V1: PASS.
- game/ terrain and mission views go: Locations_decls.h's SimUnit / SimWaypoint / SimUnitList are SimData's
  COrdnanceUnit / CWaypoint / CMission::m_ordnance (m_type m_eType, m_x/m_z/m_y m_dX/m_dZ/m_fY, m_waypoints /
  m_numWaypoints the CWaypointList TVector, m_mineDensity / m_minDepth / m_maxDepth m_fDensity / m_fHeightMin /
  m_fHeightMax, waypoint m_radius m_fRadius); CMineFields / CNets take CMission*. Terrain_decls.h's SimUnitDates is
  COrdnanceUnit's entry / exit dates, CCameraProjection is sCamera::projX..projZOffset, and CMissionDate's "year /
  month" are really CMission::m_nStartMonth / m_nStartDay (the forest's season key is MMDD). scene.cpp's start minute
  and gameinfo.cpp's MissionDate read m_nStartMinute / m_nStartYear. sh3.order renamed (5). V1: PASS.
- SunHalo.cpp's offset macros go: SIM_EFFECT / SIM_EFFECT_AMOUNT are CGameSim::m_900 / m_postEffect, MAT_COLOR
  m_858._unk_0x80[0], MAT_LODBIAS / MAT_94 sMaterial::lodBias[0] / [1] (Kernel.h's exe view: +0x90 was int
  _unk_0x90[4]; the DLL view is unchanged). WaterObject's program +0x34 is sVertexProgram::errorText. V1: one accepted
  codegen-only difference: CGameSim::RenderPostEffect schedules a push 0 one store earlier.
- scene_decls.h's SSkyEnvironment is SH3Controllers' EnvData (ENVDATA_CLASSID 0x2C913C15; same layout: e.g. fogDistance
  = m_fCamZMax, the two pads m_fCamZMin / m_fCamAngle); CGameInfoCalls (unused, a second declaration of CGameInfo) goes.
  V1: PASS.
- Sea.h's SeaMesh is the water object's sGeometry (verts / norms = vertices / normals, colors = the per-vertex buffer
  _unk_0x64, cast where the foam writes it); Sea.cpp's normal-map texture +0x3c is sTexture::pixels. Users Sea.cpp,
  SeaFoam.cpp, WaterObject.cpp, SH3Sim/Sim.cpp. sh3.order renamed (CSeaFoam::Update). V1: PASS.
- ConfigureMan.h's figure-light views are SH3Controllers' classes: SFigureLightSet is ConfigureBumpMap (0x3EA579E4;
  parts[0..3] = m_Body / m_Head / m_Eyes / m_Helm), SFigureLightCtl is BumpMap (0x180FF4A7; light = m_Params),
  SFigureLight is BumpParams (enabled = m_b2E). sh3.order renamed (CCrewFigure::SetLight). V1: PASS.
- gameinfo.cpp's mission +0x4c is CMission::m_szBriefing (the random patrol's description). V1: PASS.
- gameinfo_decls.h's CLibFlagsObject goes: its slot 3 GetFlags is sRefTarget::Message (the report flags object,
  ReportCamera.h REPORTFLAGS_ID), as PageGame.cpp already calls it. V1: PASS. game/ views left: CDetection (Sensors
  pass), SCrewRec (= PageBarracks_ext.h CSlotDef: C6 with the crew records), STorpA0 (pointee type unknown), and
  the unknown-region pads.
- EventCamera: its own IEventListener / IHitRegistry are SH3Collisions' IExplosive / IHitListeners (CHitListener::OnHit
  reads SRayHit::m_pSource; the registry's slot 1 is now called as Register); the CameraParams / FollowPath it creates
  are written through camera's CCameraParams (m_fAngle, m_fClip, m_fFar, m_bFreeMode, m_nEnvironment) and
  CFollowPath (m_szStart / m_szTarget). FollowPath.h's CRuntimeFollowPath is under CAMERABEHAVIOR_EXPORTS (the camera
  DLL's own; line count kept). dll_check/eventcamera.json renamed. V1: renames, vftable symbol names, and one accepted
  codegen-only difference: StartEvent's inlined strcpy swaps base / index registers.
- EventCamera's root / owner reads (+0x7F8, +0xB4, +0x818) are CGameSim::m_player / m_b4 / m_818 through
  Sim/SimScene.h (EventCamera.cpp before its #line, EvLaunch.cpp); EventCamera gets /I MessageNet for GameSim.h
  (build.json, vcxproj). V1: PASS.
- SH3Collisions' CTerrainCollider moves from its TU into the new TerrainCollider.h (with its messages); EventCamera's
  collider writes (+0x5C, +0x60, +0x64; message 0xFACB8AF1) are m_fRadius / m_n60 / m_n64 / MSG_SET_MASK. V1: PASS;
  check_dll: no export change (EventCamera, SH3Collisions).
- EvLaunchBomb: m_pBomb / m_pWeapons were the airplane's AI commander and the airplane: now cmdr_AIShip *m_pAI
  (AISHIP_CLASSID) and unit_Airplane *m_pAirplane (AIRPLANE_CLASSID). The chain +0xFC / +0x4C / +0x84 / +0x2C is
  m_nFC (the target contact, CAIPoint) -> m_Link.m_pTarget (CSimLinked) -> m_Link.m_pTarget (the unit) -> target, as
  SH3Sim's AIAirplane.cpp walks it; +0x3D4 is m_pBombs (m_nC the next bomb), +0x2A8 m_v2A0.v[2] (the forward speed).
  EventCamera has no raw reads left. V1: PASS.
- Menu/NavMap.cpp's own declarations of DrawLib's drawables (CDrawingObject / Bitmap / Lines / Primitive / Text) go:
  DrawLib/DrawingObjects.h gets sh3.exe's view of the constructors (DRAWLIB_CTOR in DrawingBase.h: the DLL declares
  them, the client has in-class noinline bodies) and NavMap includes it. SSelectionViewV / STubeOffsetsV are
  unit_Submarine::m_pWeapons / wpn_SubTorpedoSys::m_fLimit[2] (the fore / aft launch points). V1: one accepted
  order-only difference: NavMap.cpp's .data variables are placed in another order (DestroyMapViews' addresses).
- Menu/Gui: CGuiDials::m_extra is int[12] (it was float, written through DIALS_EXTRA as ints): the interior-light
  variables handed to SH3Controllers' SelfColor::SetVariables (was IDialsCtl slot 16 SetExtra). IDialsCtl stays as
  Dial's view (slot 14 SetValues): SH3Controllers/Dial.h cannot be included in sh3.exe, its DialCore.h has the act's
  own 0x48-byte CDial (a second class of that name; C9). StateDump prints the same bits (dumps stay comparable).
  Periscope.h's comment updated. V1: PASS.
- PageNetSession.cpp's second declaration of CNetChat (with IChatInput / IChatInput2) goes: it includes
  Menu/ListModelCtl_ext.h (Update = Action, Attach = Assign, m_input.Send = INetTextSink::AddText, m_input2.Reset =
  ISaveLoad::ConfigObject). V1, accepted codegen-only: CPageNetSession::Message passes AddText's float 0 as push ecx /
  mov [esp], 0 (and a jump size, padding); ResetAlpha's unwind funclet frees through CNetChat::operator delete
  (EngFree, folded with the global delete it called before).
- The boat-choice lists: PageNetSession.h's CChatLines (entries CChatLine / CMissionEntry) and PageSingleMission.h's
  CMissionUnitList (entries SMisUnitEntry, read through a CReplayList cast) are Menu's CSubTypeList (the list
  CSubTypeList::Fill fills) with CSubTypeItem entries (moved from MapTools.cpp to SubTypeList.h; m_campaign / m_cfg =
  m_type, m_date = m_year). CSubTypeList gets the ctor / dtor and PageNetSession.cpp's Clear / Get. sh3.order renamed
  (2). V1: PASS with the renames paired. PageUboat.h's TNodeList and PageReplay.h's CReplayList (the same list shape,
  differently fitted inline / out-of-line members) stay apart.
- SH3Controllers, Kernel fields (batch 1): Caustics, EffectChoices, Lod read sObject::world / world.t / local.t and the
  render list _unk_0xa0; Label's category lists are &controllers / &_unk_0xa0 / &subObjects; InteriorLight and
  CityLights read sLight::color / lit; RayTracedHalo the render list. V1: PASS.
- SH3Controllers batch 2: Kernel.h's client sMaterial pad +0x3C..+0x4B is split (+0x40 selfColor, SelfColor's packed
  colour); SelfColor / RadarView write selfColor / _unk_0x4c, CityLights _unk_0x80[0], MipMapBias lodBias[0],
  SpecularMask the pixel shader _unk_0xa0; MeshAnimation reads its geometry controllers as sController (target,
  _unk_0x38). Left: MinRenderDim (+0x28 / +0xA8: sObject's own +0xA8 is the min render dim, Object.cpp), WaterReflection
  (camera +8, object +0xB0), Caustics' gliGenericImage (no declaration yet). V1: PASS.
- SH3Controllers batch 3: SH3CtlCommon.h's CannonGunCtl view and MoveCannon's CannonGunView go: the gun controller (class
  0x3657B05F) is SH3Sim's wpn_Cannon (Sim/Cannon.h, CANNON_CLASSID). AimCannon / MoveCannon read m_Link.m_pTarget (the unit,
  CSimUnitBase: its object, m_Frame.r), m_Yaw.m_f14 (bearing), m_n130 (mode flags), m_p158 (barrel); SetBearing /
  SetElevation / ElevationFor / RangeFor are OrderYaw / OrderPitch / vf33 / vf34. Accepted (codegen-only):
  MoveCannon::Message passes vf33's second argument as float 0.0f (sub esp + mov) where the view pushed int 0 (same bits).
- SH3Controllers batch 4: GenControl's generators (class 0x2D4176A5) are Particles.act's ParticleGenerator (include on
  comment line 3, no line moves): m_bStopped / m_fAge / m_RunMode, and GenSpeedControl's float indices g[0x13..0x1B] /
  g[0x37..0x39] are m_VelocityScale / m_WeightScale / m_SizeScale / m_OpacityScale / m_LocalWind[3] / m_Velocity[3].
  BumpMap reads the parallel / ambient lights' sLight::lit and writes geometry->_unk_0x64. Accepted (codegen-only):
  BumpMap::BeforeRender's pixel-shader constant products after VectorInverseRotate use other stack slots and order.
  C9 note: RayTracedHalo.h's HALOLIGHT_CLASSID 0x2D4176A5 is the ParticleGenerator class id.
- SH3Controllers batch 5: ShellCounter reads CGameInfo by name (m_1fea58 / m_1fea7c / m_bLaunchRequest / m_1fea98 /
  m_1fea9c / m_side; includes game/gameinfo.h), the launcher as CSimAmmo (running, m_Link.m_pTarget), the units as
  obj_Hydro (target, SSimFound::m_p -> CUnit::m_nSide), the fight commander's cmdr_AIFight::m_pE8 point (m_Link). V1: PASS.
  C9 notes: ShellCounter sets CGameInfo::m_bLaunchRequest (+0x1FEA75) for each player shell, which gameinfo.h calls a
  launch on a flooded tube; m_1fea58 >= 0x4E (patrol over) was read as a shell-count limit.
- SH3Controllers batch 6: Kernel.h's sObject::_unk_0xb0 is a bool (the in-view flag); gliGenericImage has one declaration
  (clients and the DLL's KERNEL_GLI_IMAGE TUs; the other Kernel TUs still don't see it). Caustics reads width / height /
  format / pixels, WaterReflection cam->pprev and _unk_0xb0, UnitMark sInput::keys / prevKeys [0x6E] / [0x11],
  MinRenderDim the geometry's _unk_0xa8 as a float (as SH3Sim's Hedgehog / KGun). Accepted: CausticsClass's
  `delete img' passes 0x18 (was 1, the empty view) to VS2022's sized operator delete, the CRT's, which ignores the size.
- SH3Controllers batch 7: InteriorLight.h's IntLightEnv goes: the light's id0 is the game root, CGameSim (CtlScene.h);
  "mode" / "mode2" (+0xC / +0x10) are sRuntimeInstance::ID[0] / ID[1], the sun m_sun. WatchMan's own pad +0x9C and
  m_nA8 are m_vAngles[3] (the rest orientation) and sObject *m_pRef (WATCH_ANGLES / WATCH_REF go). V1: PASS.
- SH3Controllers batch 8: BirdCtrl's BirdUnitGrid / BirdUnitList go: the grid is CGameSim::m_terrain (CTerrain:
  m_sectors / m_numSectors / m_curX / m_curZ; CTerrainSector m_gridX / m_gridY / m_maxHeight), the list the player's
  CSimController::Get44980() (SSimAutoList::m_pCtl, SHIP_CLASSID). SH3CtlCommon.h's SEA_CLASSID / SEA_WAVES_OFFSET /
  WaveField go: the "sea" is the game root (GAMEROOT_CLASSID 0x775ABC28, CGameSim) and its wave field CGameSim::m_water
  (CWaterObject, GetHeight slot 17); FloatingObject / UnderWaterFloatingObject hold a CWaterObject *, SearchLightEffect's
  halo list is m_water._unk_0xa0. Includes on blank / comment lines or in front of a #line (no __LINE__ moves).
  Accepted (codegen-only): SearchLightEffect::Action's world-matrix product uses other registers and swaps the operands
  of single (commutative) additions; CUnitMark::BeforeRender reads m_fWaterY after the GetHeight call instead of before
  (sh3.exe's CWaterObject::GetHeight 0x502800 does not write the controller), stack slots shift.
- SH3CtlCommon.h's WATCHMAN_IFACE is a static_cast to IWatchMan through WatchMan (was +0x40 by hand). V1: PASS.
  SH3Controllers has no FLD / raw offset reads left.
- Kernel batch 1 (Kernel.h line for line, its DLL-view inlines carry __LINE__): sObject::_unk_0xa0 / _unk_0xa4 are typed
  sController * (render controllers) / sSector * (current sector); sGeometry::_unk_0x6c is one declaration; the DLL view
  of sMaterial names +0x3C..+0x4C (selfColor, three floats) and lodBias[4]; sCamera's members (+0x108..+0x1D8) are one
  declaration (the client pad +0x160..+0x1DB goes). Object.cpp / Load.cpp read them by name: FLD / FLDP / OBJ_RCL /
  OBJ_SECTOR / CAM_LIGHTS / CAM_NLIGHTS / CAM_LIGHTSTATE / MAT_COLOR2 / MAT_SRCCOLOR / OBJ_RCLIST go; Load.cpp's controller
  targets are sLight::intensity / color / dirty and sTransform3DController::tr / tr.t / tr.flag; the geometry copy reads
  sKeyController::source. Users that held the two sObject fields as ints: EnvSim/Rain.cpp (sector walk),
  FastParticleGenerator (saved render list), CameraManager (m_nStatus = the camera's sector: C9 name). Accepted
  (codegen-only): sCamera::SetParameters' frustum-plane loop runs its pointer 4 bytes later with other stack slots, and
  p[3]'s sum adds p0 / p1 in the other order (commutative, exact).
- Kernel batch 2 (Kernel.h line for line): sGeometry's int fields are typed and named: tcIndex[4] (+0x48, unsigned short *,
  per stage the tex coord index of each face corner), strips (+0x9C), drawList (+0xA0, sDrawListHeader *), texCoordDim
  (+0xA7), minRenderDim (+0xA8, float); sObject::_unk_0xa8 is float sortBias; sPointSpriteGeometry's +0xAC is sizes, +0xB0
  pointScale[3] (D3DRS_POINTSCALE_A..C); sPixelShader's members are one declaration (code / codeSize / shader / errorText,
  +0x39 loaded). OTLENG_dx.CPP's FLDP accessors (GEO_* / PSG_SIZES / PS_* / OBJ_SORTBIAS) and KernelImpl_Load.h's
  GEO_TEXIDX / GEO_STRIPS go (faces / texCoords / _unk_0x64 / _unk_0x68 stay void *: cast at use, a tex coord is 2..4
  floats). Users updated: game (Terrain, WaterObject, scene), EnvSim (ShipWake, VisualDamage), Particles (both generators),
  camera (CameraManager), SH3Controllers (BumpMap, Flag, MeshAnimation, CityLights), SH3Sim (Hedgehog, KGun) - their
  `*(float *)&' / `(int)' puns go. Accepted (codegen-only): sGeometry's copy ctor swaps esi / edi; its default ctor copies
  fDefMinRenderDim with movss (was mov); ShipWake::Action stores tcIndex[0] before the numFaces load, and two stores swap
  base / index registers.
- Kernel batch 3: OTLENG_dx.CPP's last offset reads go (SetViewport: sCamera::viewLeft..viewBottom / scaleY; the
  material's lodBias / _unk_0x80 stage colour; sPixelShader::shader; the active camera's nLights / lights). V1: PASS.
- Kernel batch 4: the client-view pads that the DLL view names go, one declaration each: sTexture::depth,
  sTextureManager::voidTex / active[4], sAssocTable's buckets / pos, cEngAnswer's path / tex[4] / pendingTex / fromFile /
  merging (+0x2238: sh3.exe's scene loader sets it around its loads; scene.cpp's _unk_0x2238 / _unk_0x2234 are merging /
  fromFile). Kernel.h's remaining _pad_* are alignment padding. V1: PASS.
- Sensors: Sensors/SensorsObj.h goes. Its CSensorsObj (the "sensors node", object {0, 0xe3515253}) is SH3Sim's
  cmdr_AIFight (AIFIGHT_CLASSID; cmdr_AIShip where the map reads m_nFC), its m_d8 table SSimArmament (m_4 = m_pWeapons),
  m_detections cmdr_AIFight::m_pE8; CSensorParams is obj_Sensor (m_range = m_fMaxRange, m_cosMax / m_cosMin = m_fMinBearing /
  m_fMaxBearing after Init, m_bActive = m_bD8); GameInfoSensor_decls.h's CDetection is CAIPoint (m_target = m_Link.m_pTarget,
  m_flags = the low byte of m_nFlags: Sim/AICmdr.h's +0x14 union gains unsigned char m_cFlags, as sh3.exe reads a byte;
  m_flags2 = m_n18, m_range = m_fRange, m_70 = m_afRate[3]). GetSensor (0x4a50f0, NavMap.cpp) is an sh3.exe-side member of
  cmdr_AIFight. Renames (sh3.order): GetSensor, CSensorsCtl::Detect. V1: PASS (with the pairs). C9 notes: obj_Sensor::m_bD8 is
  the "switched on" flag; GameInfoSensor's "m_d8->m_4 set" is the commander's gun list.
- Sensors 2: Sensors.cpp's SSubController / SSmokeSource / SPropeller views go. The unit controller (0x2dd99997) is
  SH3Sim's unit_Ship (SHIP_CLASSID; CSensorsCtl::m_pSub), Detect's obj a CSimUnit, the occluders obj_Hydro: m_pos =
  m_Frame.t, m_fVelX / m_fVelZ = m_Frame.r.m[0][2] / m_Frame.r.m[2][2] (the heading column, not a velocity), m_fMinWidth /
  m_fWidthScale = m_v124[0] / [2], m_pUnit = SSimFound::m_p, m_fKeelDepth = m_f180, occluder width scale / min = m_fLength /
  m_fBeam, m_fNoise = m_300.m_f14 (eng_rpm), m_pProps / m_nProps / m_fSpeed = m_pRecs / m_nRecs / m_fRate, m_pSmoke =
  unit_Submarine::m_pParts (obj_Extensible::GetHeight), GetAllUnits / GetUnits / GetVisibility = Get44980 / Get45988 /
  GetLight; +0xf4 = m_vV, CUnitGroup +0x24 = m_units, GameplaySettings +0x24 = m_bSwitch[9]. SUnitNode / SGeomBox stay
  (Detect's LTCG operand order, see the comment). Rename: Detect. V1: PASS.
- sh3commands: the four _decls.h views go. CGameInterface (m_msgBox +0x83c) is CGameSim (m_gameInfo); CRecognitionManual
  (m_open +0x8c) is CPageRecognitionManual's MenuItem::m_state; sSensorStations / sSensorStation are unit_Submarine::m_pParts
  / obj_Extensible (m_enabled = sController::running, m_bearing / m_targetBearing = m_fB4 / m_fB8); PosObject is sObject
  (x / z = local.t[0] / [2], m_28->m_74 = geometry->bboxMin[1], m_94 = world.t[1]). V1: PASS. C9 note: SoundCmd::IsStationActive
  tests whether periscope `station` (0 attack, 1 observation) is still moving, not a sonar station.
- Menubase: the raw reads go: sInput +0x41c = keys[6] (menucontrols.cpp, x3), the cursor material's +0x50 = textures[0],
  sTexture +0x28 / +0x2c = width / height, MenuItem +0xd8 = MenuControl::m_focusable (menumanagers.cpp; its menucontrols.h
  include shares the .bss comment's line, so the __LINE__ users keep their numbers). V1: PASS.
- camera: CameraManager's root writes are CGameSim::m_930 (the active camera's optical zoom; scene.cpp scales the waves
  by it) and m_bRestartRequested (ActivateCamera sets it: C9, the name is doubtful); CBCommon.h's CBSea / CamSea +0x2A8 is
  CGameSim::m_water; ElasticPendulum's CBMech (0x2DD74AF8) is CSimUnitBase (m_bActive = m_bStarted, m_Rot = m_Frame.r.m,
  ToMech = GetPointVelocity); ShocksCollision's CBShocks (0x3657B05F) is wpn_Cannon (m_pSource = m_p158, m_fShock /
  m_fShockMax = m_f168 / m_fRecoil: the camera shakes in the frame the gun fires). GameSim.h includes <windows.h>; the
  CameraManager project gains the MessageNet include path (vcxproj, build.json). Removed structs keep their line count
  (__LINE__). V1: PASS.
- Particles / SdAmbient / SH3ColManager: FastParticleGenerator's sCameraView goes (sCamera: viewportTop / Bottom,
  projX..projZOffset, lights / nLights); SdAmbient's geometry +0x88 = sGeometry::center (with radius); SH3ColManager's
  CTerrain / CTerrainHeights view is game/Terrain.h's CTerrain (m_tiles) and TerUtils.h's CTerrainTiles::GetCorners.
  V1: FastParticleGenerator::BeforeRender changes register allocation and the order of the independent per-component
  subss / mulss (the same operations; one movaps register copy fewer) -- codegen-only, accepted. Kept: SH3Collisions'
  SExplosionHit pad (our own FITTED record, contents unknown); CPCollisions' controller +0x4C (class not identified).
- SH3Collisions' CRigidBody view goes: it is SH3Sim's CSimUnit (the obj_Hydro found by HYDRO_CLASSID): m_bStarted,
  m_fMass, m_vCenter, m_Transform = m_Frame; FindShooter = Get44988 (19), GetPairFactor = vf27 (27; its third argument the
  other body, passed as float * as SimUnit.h declares it), GetFactor = GetImpulseFactor, ApplyTorque = AddDelayedImpulse,
  SetHalves = vf32, SetPosition = MoveTo, UpdateTransform(0) = ToTarget(false). Rename: ImpulseBetween. The restore of the
  saved frame in SH3ColManager::Action is written *(Transform3D *)&m_Frame (through SSimFrame::T() the function gained a
  stack realignment). V1: Action's matrix-vector product of the box centre interleaves its three components differently
  (the same loads / multiplies / adds, the per-component sums in order) -- codegen-only, accepted.
- SH3Sound's Sound.act views go: SdCommon.h's SoundSource (declared again by its slots) is Sound/SSource.h's
  SoundSourceCtl (m_szName = SoundInfo::name, m_b242 = loop, m_nPriority = category, m_szIdent = m_sz270; vf21 =
  SetPitch, GetPosition / GetLength = GetPlayPos / GetPlaySize), ISoundMgr and SdMusic's ISoundMgrClass are
  Sound/SoundMgr.h's SoundMgr (SetParam = SetFade, Reset = Clean, Load = LoadSoundData, GetStats(SoundStats *),
  GetStream = GetFileCache); SdMusic's MusicLoad is Sound/SoundFile.h's MemoryFile, handed to MemoryFileCache::Add
  (slot 0); the gramophone ("SoundPlaylist2") is Playlist.h's CPlaylist (+0x140 m_szIdent, +0x240 m_szDir,
  +0x340.. m_nPlayMode / m_nPreload / m_nPreloadMode / m_nWaitMode, m_bUseEq / m_bCanUseEq, m_b3AC / m_b3AD,
  m_nCategory, m_nCurrent); SdSubCtl's "DepthCranks" is SdPlaylist.h's SdPlaylist (vf16 / vf17 = Enable / Select,
  +0x178 m_nFiles); CSoundFinder reads the three identifiers by name. SdCommon.h includes the Sound headers with
  "New" mapped back to Kernel's CreateInstance (Sound.act renames it for itself; FITTED). SoundInfo::name is
  written qualified (sController has a name too). V1: only CreateSoundSource's static local and guard change
  their mangled names (the function's return type); the code is the same.
- SH3Sound's offset reads (FLD, removed) get their classes: SdDetect's sonar is obj_Sensor (m_nType, m_fMaxRange),
  its platform cmdr_AIShip (m_nFC the chosen contact, a CAIPoint: m_Link.m_pTarget, m_fRange, m_afRate[3], m_nFlags;
  m_pD8->m_apSensors[3]; m_pGame->m_player), linked into the ship's render controllers (sObject::_unk_0xa0, as
  CObjectSweep's 0x10 walk); the sky's weather object is EnvSim (m_mgr.m_nPrecipitation, +0x404); SdSplashWave's
  sub-objects are EnvSim.act's FastGenHeightControl (m_bStopped) / FastGenSpeedControl (m_f88); the listener is
  Sound.act's SMicrophone (m_vPos); SdMusic / SdSubCtl read CGameInfo::m_1fea58 / m_1da484 (game/gameinfo.h, no
  new include path needed); SdSubCtl's submerged test reads sGeometry::faceIndices / bboxMin / bboxMax. SdScene.h
  includes gameinfo.h, SEnvMgr.h, GeneratorControl.h; SdDetect.h AICmdr.h / Sensor.h on former `//` lines.
  V1: four functions differ only in g_pListener's mangled name (now SMicrophone *).
  C9: SdDetect::m_fSpeed is the contact's sonar detection rate, not a speed.
- SdShipCtl's two SonarTarget identifier writes ((char *)c + 0x48) read SonarTarget::m_szIdent. V1: PASS.
- Multiplayer: Client.cpp's and SessionInfo.cpp's CGSBitStream views go; both include GameService/Source/GSBitStream.h
  (the view's m_bRead / m_pBuffer / m_nSize are m_pRead / m_pWrite / m_nPos, read through GetSize()); Client.cpp's
  inline SerializeInt moves into the header (FITTED). V1: PASS.
- Multiplayer: TMPCreator (FileTransfer.cpp and NetworkTester.cpp had a copy each) is in MultiplayerShared.h. V1: PASS.
- Multiplayer: Pages.h's SPageSession (0x1a8 bytes, id at +0x1A4) is CPageRecord, the record the session list is
  built from; its empty destructor in IcfFolds.cpp goes. V1: GetSession / FindSession / GetX renamed by the return
  type; ClearSessions calls ~CPageRecord where it called ~SPageSession (both the empty destructor the original
  folds to 0x100085e0). Kept (documented above): Master.cpp's page views (Pages.h's inline GetPage and Poll).
- CommunityPatches (Stiebler): CPStieblerCmd.cpp's and CPStieblerSim.cpp's PlayerHull copies are one, in the new
  CPPlayerHull.h (included where the copies stood, a plain function in each TU's anonymous namespace: marked inline it
  was inlined into two callers); it reads the loader root's first controller as sRefTarget::controllers, the
  controller's +0x4c stays (class not identified, as CPCollisions'). MenuModal reads CMenuInput::m_modal
  (menubase/menuruntime.h), BdURadio CMisUnitsConfig::m_log2. V1: PASS. Left: CountSurrenderExcluded's SCrewRec reads
  (C6); CPHsieSensorsCalc.cpp's PistolAllSelectedTubesOf (the unit test fakes the TDC / tubes by offset).
- CommunityPatches: PistolAllSelectedTubesOf moves from CPHsieSensorsCalc.cpp into CPHsieSensors.cpp and reads CTDC
  (m_pTubes, m_nSelected), wpn_SubTorpedoSys (m_pTubes, m_nTubes), STorpTube::m_pTorpedo, amun_Torpedo::m_pSteer
  ->m_b24 (the user's choice, 2026-12-13); test_cp_hsie_sensors.cpp's TestPistol, which faked that memory by
  offset, goes (the logic is covered in-game only). V1: the function renamed (namespace, parameter type), code the
  same; its hook calls the new name. Unit tests: hsie_sensors passes; test_cp_tycho's folder-creation check
  (TestFolderCreation, untouched) fails in this environment.
- GameService library (the user chose to unify it in C5, 2026-12-13), timers: CGSTimer (five copies) and CGSHiResTimer
  (four) are GSTimerBase.h's (the GS_CLASS_CGSTIMER guard goes). CGSTimer is 0x14 bytes (m_n[2], never read; the
  embedded timers of GSLink, GameLobbyLan and GSRegistry fix it), where GSTimer.cpp and GSTimerBase.cpp had m_n[3].
  GameServer.h's CGSHiResTimer view was a 4-aligned blob; with the real __int64 members CGameServer is 8-aligned and
  its explicit _pad4 at +0x04 is the compiler's padding after the vptr (removed). V1: ??_G / ??_ECGSTimer pass 0x14
  for 0x18 to VS2022's sized operator delete (the size is ignored; vc71 passes none) -- accepted, to be confirmed.
- GameService lobby group: new GSSettings.h holds CGSSettings / CGSLobbySettings (the copies in GSLink.h, GSLobby.h,
  GSLobbySettings.cpp and Lobby.cpp go, with the GS_CLASS_CGSSETTINGS guard); GameServer.h's CGSSession view goes
  (GSSession.h; m_n50 / m_n54 named m_nMaxPlayers / m_nMaxSpectators, the counts unsigned as the server's view had
  them); GameService.h's IGSLobbyCore / IGSLobby / GameClient blob views go.  Slot 3 settled as Join(char *name,
  void *password) (GameLobbyRemote's is the login; the plug-in passes the session name).  The plug-in's lobby uses
  the library's classes: CLobby derives from IGSLobbyCallback (OnSessionGone, OnSessionPlayers, OnClosed), Lobby.h's
  ILobbyCallback and Session.h's SSessionInfo go; CSession::Set reads SGSSessionInfo by the library's names (the
  crosswise fields spelled out).  The lobby factories are declared in GSLobby.h.  V1: CGSSession::RemovePlayer
  loads m_nCountB before m_nCountA in one sum (operand order only); CLobby's vftable symbol renamed -- accepted.
- GameService results / message / packer: new GSResult.h holds SResultEntry / SGameResult (the copies in GSResult.cpp,
  GSPacker.h, GameServer.h and IcfFolds.cpp go).  GameServer.h's CStaticMessage and CGSPacker views go (GSMessage.h,
  GSPacker.h).  GSMessage.h's CStaticMessage takes the server's SGSMsgHeader base (the handlers' +4 view) and the
  0x100 bytes it lacked (m_Tail; 0x1604 = the stride of m_MsgA / m_MsgB and m_Send / m_Recv), so GameClient.h's
  m_SendPad / m_RecvPad go.  V1: ??_G / ??_ECStaticMessage pass 0x1604 instead of 0x1504 to VS2022's sized
  operator delete (as with CGSTimer) -- accepted, to be confirmed.
- GameService select / registry / trace: new GSSelect.h (SGSFdSet, CGSSelect), GSRegistry.h (CGSRegistry, CGSIdMap,
  CGSPlayerTable, g_GSRegistry) and GSTrace.h (STraceLog) take the classes out of their .cpp files; GameServer.h's
  views of all five go.  V1 PASS.
- GameService item base / ClientPlayer: GSItem.h is the one declaration of CGSItemBase and ClientPlayer (GSTask.h's and
  GameServer.h's CGSItemBase views and GameService.h's ClientPlayer go; GameService.h includes GSItem.h).  The base's
  +0x04 is m_nId; ClientPlayer takes GameService.h's names (m_AddrA / m_AddrB are CGSAddress, so GameClient.h's AddrA /
  AddrB take their addresses).  Slot 1 is Release (the views had Reset / OnRemove): CGSTask::Release, CGSService::Release.
  V1: the renamed symbols only (CGSPlayerList's destructors call ?Release@CGSTask).
- GameService SByteFifo: new GSByteFifo.h; GameService.h's, GSLink.h's and IcfFolds.cpp's copies go.  V1 PASS.
- Client interfaces and MessageNet's transport: new GameService/Source/GSClient.h holds IGSClient (the library's names;
  Client.cpp's slot-placeholder view goes: Uninit = Close, Close = StopTime, Start = StartTime, Stop = StopGame,
  SetStarted = LockSession, SendA..E = SendToOthers / All / Waiting / New / Ready) and IGSClientCallback, which is
  the plug-in's IClientEvents (the OnReceive_* names are CClient's Trace texts; the other slots the library's names
  and every type the library's; the empty slots keep their `ret N`).  The plug-in's +0x24 "IGSClientCallback" and
  Replay.h's IReplaySource are MsgNet::INetTransport (IMessengerDll.h): slot 1 SendNetChunk (attested by the replay
  reader's Trace text) returns int (the mux passes the result on), slot 2 GetChunk(void **, unsigned int *, unsigned
  char *machine) (the plug-in writes the sender's slot there).  Slot 1's reliable flag is bool: the original OnSend
  computes (!reliable + 1) << 5 and the mux forwards it with a plain push (CReplayMux::Write's third parameter is
  bool too).  CReplayMux derives from INetTransport (Post / Read = SendNetChunk / GetChunk).  V1: the renamed and
  retyped functions compare equal to their old bodies; CClient's ctor / dtor name the new vftables; SendMessage
  narrows size to the library's short once (movzx; the callee reads the same 16 bits) -- accepted.
- The plug-ins' last duplicates (class_dups.py per image): SH3Sim's CSimSea / CSimIDFind (two copies each, FITTED
  slot calls: a member call would bind CWaterObject::GetHeight directly; the dword ID avoids SIDNet's imported copy
  ctor) move to SH3Sim/SimCalls.h; SH3Collisions' IRuntimeSwitch (three copies) to RuntimeSwitch.h, and
  SH3ZonesCtrl.cpp includes ColisionableObject.h for IObjList / CMsgFinder.  V1: UpdateZones names s_pObjList's
  symbol PAVIObjList (was the struct copy's PAUIObjList) -- name only.
- Kernel's cAnswer / cServer: Kernel.h includes cServer/cServer.h (the network library's own header, which still
  sees nothing else of Kernel.h) instead of its DLL and client views; the client view's pads were the members, so
  sh3.exe's CSceneLoader reads cAnswer::data (was _unk_0x2010).  V1, accepted (codegen only): CSceneLoader::Answer
  passes GlobalFind the chunk pointer it has just read through Chunk() from a register (the same member, no store
  between) instead of reloading it; SH3Controllers' ReleaseSpotMaterial: its loop end (the end of the static
  s_SpotMats) is named after another neighbour (SearchLightEffect.obj's data moved by 8 bytes) -- same code.
- SH3Sound's SdAmbient: new SdAmbient.h (with AmbientSounds); SdAmbient.cpp keeps its line count with `//` lines,
  SdAlgo.cpp's one-member host-class stand-in goes.  SimData's TNamesMap: new NamesMap.h (with <map>) for
  Mission.cpp and UnitNames.cpp.  V1 PASS.  Kept: MessageNet's public TIDManager (IMessageNet.h's opaque
  IIDManager-derived declaration for the clients; the DLL's class derives from its private CIDManager, and the
  exported GetDefaultIDManager's name needs the template); FileManager's CIniFile::strEntry / strSection are
  out-of-class definitions of nested structs, and CommunityPatches' Hsie / Stiebler nested structs of two
  different classes (class_dups.py counts them by name).
- Sound's Mp3Stream: new Mp3Stream.h (+0x00 m_nRead, as SoundFile.h had it; Mp3Stream.cpp called it m_nState);
  SoundFile.h includes it and mpglib/mpglib.h for mpstr instead of its opaque copy.  V1 PASS.  class_dups.py now
  finds no duplicate in any image apart from the keeps listed above and Master.cpp's page views.
- The pages' last raw reads: CMisUnitsConfig::m_net (+0x2c18; PageGame, PageNetSession, PageReplay: the session
  state the master gets), CMission::m_szBriefing (+0x4c; PageMissionOrder), CListBinder's controller list
  &list->controllers (sRefTarget +0x24), PageCareerMain's m_108 a MenuButton (vanilla menu_1024_768.ini: item
  0x64000005 Type=1032 Button; m_124 = 0xd).  V1 PASS.  Kept (inventory.py's remaining hits): PageDeckgun's
  CCamUserData::m_nCamera read (+0x40): camera/GameCameras.h includes "TRuntime.H" through the camera project's
  include path, and a relative include changes TRuntime's __FILE__ string (EngAlloc's argument; tried, V1 showed
  it); the world's first controller's +0x4c (CPPlayerHull.h, CPCollisions.cpp: class not identified); the H.sie
  shared block (CPHsieCoreCalc.cpp, our layout); scene.cpp's chunk bytes (+0x11 of the editor's data); Modernization's
  MODCAMI (a table of offsetof(sCamera, ...)); CMapView / CPeriscopeView / CRadarView are real classes.
- CameraBehavior: CShocksCollision's "CBImpact" view is SH3Collisions' sAmmoDamageInfo (AMMODAMAGEINFO_CLASSID;
  +0x28 m_fMaxRadius, slot 9 GetDamage), CRestrictedRotation's +0x158 is wpn_Cannon::m_p158 (the barrel; Sim/
  Cannon.h).  Line-for-line (both TUs have __LINE__).  V1, accepted (codegen only): OnCollision passes GetDamage's
  armor 0 as 0.0f (a mov of the same zero bits instead of push 0) through the same slot.  Left: OnCollision's /
  OnExplosion's event data: done next.
- CameraBehavior's collision listener is SH3Collisions' IExplosive (the registry, Message(0x095BC8D4), is
  IHitListeners): ICollisionListener's slots 1 and 3 are OnHit(SRayHit *) and OnImpact(STerrainHit *).  The
  offsets match member for member (+0x3C m_pObject, +0x44 m_pSource, +0x24 m_vDir, +0x4C m_fDamage; +0x0C
  m_vPoint, +0x2C m_fEnergy, +0x30 m_pBody, whose "->parent" (+0x2C) is sController::target).  Line-for-line.
  V1: symbol names only (OnCollision -> OnHit, OnExplosion -> OnImpact, the vftables' names); the bodies are
  identical.  C5's inventory is now down to the keeps listed above.
- The three FLD macros (SH3CtlCommon.h, SoundCommon.h, CBCommon.h) had no users left: each is a comment line now
  (line counts kept).  V1 PASS.

**C5 done** apart from V3 (the after-C5 milestone, which also covers C1-C4). The COMDAT bodies were settled earlier
("Duplicate out-of-line bodies" above; 136 names now, the same kinds). For V3, the 665cc257 build (the cleanup's
start; build\cleanup_base\images has been advanced commit by commit) was rebuilt into build\v3_before (images and
maps, 2026-12-13); the after build is build\vs2022\Release at 17b05fa8.

**V3 for C1-C5 (the after-C5 milestone, 2026-12-13): nothing observable moved.** The user played the same new
single mission in both builds (StateDump=1, MessageLog=1, RandomLog=1); v3_compare.py before after:
- statedump_1.txt, statedump_ini.txt, RandomLog.log: identical. (RandomLog=N logs at most N lines, so with N = 1
  this compared the WinMain seed line only; found at the C7 V3, which uses N = 2,000,000.)
- MessageNet.log: 2,605 of 2,982 lines differ, every one in the messenger time stamp: payload field 0 (+4), and
  sHydroStatMsg's +6, are the same value as the line's t= (a live run: the clock follows the frames; the --no-time
  case). With t='s value masked in the payloads all 2,983 lines are equal.
- SimDataIDs.log: 49,214 / 43,520 lines. From the mission's load (the first ret SimData+19848) both have 43,468
  lines and they are equal (ret= / obj= dropped). The 5,694 extra lines of the before run come first: the
  single-mission list loads each mission it shows (object 0 loaded and freed again at the same address), i.e.
  more browsing in that run's menu.
- compare_image.py, before against after with both maps: 28 of 28 images OK (exports, imports, vftables).
- Native suites (run_all.py, both toolchains): Mission and Stability had stopped building in C5 (the tests are
  not in V1): test_platformsinfo used the removed SPlatformLists / SPlatformData views, and test_msgnet_save /
  test_last_attacker the transport's old Send / Receive names. Fixed in fcd581a1; both pass on both. Failing as
  at 665cc257 (the same assertions, checked there): test_cp_tycho:138/140 (the screenshot folder is not created
  on this machine) and Kernel MSAA test_ms_query:104 (the device's render target). Every other suite passes.
- SH3Sim's position views go: Sim.h's SSimPos and SimMessages.h's CSimNetVal / CSimNetPos are SimData's
  CTypeID / CEarthCoords (class ids 0x10000000 / 0x20000000, the same slots: GetTypeID, IsType, Load, Save,
  the destructor; vf2 / vf3 = Load / Save). ToScene / FromScene / ToSceneScaled / FromSceneScaled /
  SimWrapPos and SimRefs_Keep take CEarthCoords*; the messages' and SimSerPos's positions are CEarthCoords
  (m_d8 / m_d10 / m_n18 = m_dX / m_dZ / m_fY); CUnit, CWaypoint and the leader's record pass without a cast.
  re/tools/data/dll_check/sh3sim.json names updated (0x10004380-0x10004400, the two vftables).
  V1: 20 functions differ only in the vftable's name; accepted by the user (2026-12-11), the one call
  difference: ??_GCTypeID / ??_GCEarthCoords (and ??_E) call MSVCRT's sized operator delete (then our
  global delete -> EngFree), where CSimNetVal's class operator delete called EngFree directly, as the
  original does (only vftable entries: the positions are always embedded). sh3.exe SetSoundVariant:
  globals placed differently.
  Open (later): a sized global operator delete (void *, size_t) -> EngFree in Kernel/EngOperators.h; the
  VS2022 build's C++14 sized deallocation sends every module's deletes through MSVCRT's sized delete (426
  calls in SH3Sim alone), where the original calls EngFree directly.
- SubCmd_decls.h's GameObject view goes; it stood for three classes:
  - the tube's torpedo (AimGun) is amun_Torpedo: slot 28 SetBC (the running depth, "depth" attested), +0xFC m_vFC[0]
    (set speed), +0xF4 m_fF4 (gyro angle), +0xF8 m_fF8. AimGun takes the floats its callers always passed as bits
    (speed, depth, gyro, f8, spread; the spread's bits still go to the tube's int m_n20[5]); the H.sie hook
    cp::hooks::TorpedoLaunchDepth takes and returns the float.
    Open: Mission/TDC.h calls the value given as the depth m_fTorpSpeed (+0x84) and the one given as m_fF8
    m_fParams[11/12] "depth"; SH3Sim's attested "depth" property says the first is the depth. Not renamed yet.
  - the weapon the TDC selects (SelectGunCompartment, ReleaseSelection, CheckTorpedoReload) is wpn_Cannon, moved to
    the new Sim/Cannon.h: vf28 / m_n130 the mode flags, m_Yaw.m_f8 / m_Pitch.m_f8 (+0xD4 / +0xF0), the recoil
    countdown m_n16C (read as a float, as SH3Sim's CAN_F), vf37 the can-fire check, m_f184 the reload countdown,
    m_n134 the type (0 deck gun, 1 AA). CheckTorpedoReload checks the gun, not a tube (name kept).
  - ManGun's argument is the contact (sUnitContact, m_type +0xFC).
  sh3.order updated (AimGun, ManGun, SelectGunCompartment).
  V1, accepted (codegen only): AimGun (float copies through movss, the hook's result through st0),
  FireTorpedo (a frame slot moved; the first launch's 0 spread stored earlier), cp::hooks::TorpedoLaunchDepth
  (returns in st0, no memcpy). Same reads, writes, calls and values.
- CommunityPatches' player-boat views go (unit_Submarine and its systems):
  - CPHsieCore's CpSubmarine / CpSubTelegraph: m_pRecs->m_fOrder, vf41; cp::core::PlayerSub() returns unit_Submarine*.
  - CPHsieSensors: SelectedSub() is g_pSubWeapon->m_pSelection->m_pView, TDC() g_pSubWeapon->m_pTDC; TorpedoPistol
    reads wpn_SubTorpedoSys (cast from the TDC's CTubeSystem view), the tube's amun_Torpedo and its m_pSteer->m_b24;
    the periscopes are m_pParts[0 / 1]->m_fB4; the diesels' damage m_300.m_pC; the crash-dive fix reads the dive
    tank m_430: m_bBlowing (+0x440, new union member over m_f10's first byte, which SH3Sim's SUB_TB read) and m_f8.
  - CPHsieRadio's CpFuelView, CPPatrolGrid's CpBoatFuelView and CPHsieCrew's fuel: m_358.m_dLeft / m_dCapacity;
    CPHsieCrew's torpedo store: wpn_SubTorpedoSys::m_Banks[0].m_p4.
  V1, accepted (codegen only): cp::hooks::UTankerContinueMission (register and load order).
  Open: Mission's CTubeSystem is another view of wpn_SubTorpedoSys (merged since: see the next entry);
  CPHsieCrew's other At<> reads are step 4.
- Tube system merge, 1 of 2 (SH3Sim): Sim/SubTorpedoSys.h names the tube, room and TDC fields (unions over the int
  arrays): STorpTube m_bOpen / m_pBlocked / m_vPos / m_pRoom / m_pNext / m_fLoad / m_bLoading / m_fLaunch / m_fGyro,
  STorpBank m_ppSlots / m_fLoadTime / m_fTransferTime / m_fLaunchWait, wpn_SubTorpedoSys m_fBearing .. m_fSpeed,
  m_fTorpSpeed / m_fDepth (were m_f11C / m_f120), m_fGyro / m_fRunTime / m_fLimit. SubTorpedoSys.cpp's TUBE_F /
  TUBE_B / BANK_F macro sites (70) use them. V1: no change.
- Tube system merge, 2 of 2 (sh3.exe): Mission/Torpedo.h (CTorpedo, STorpWire, STube) is deleted and TubeSystem.h's
  CTubeSystem / STorpedoStorage go; TubeSystem.h now includes Sim/SubTorpedoSys.h and Sim/Torpedo.h and declares
  ComputeFiringSolution(wpn_SubTorpedoSys*). CTDC::m_pTubes is wpn_SubTorpedoSys*, GetTube returns STorpTube*,
  GetTorpedo amun_Torpedo*; the pattern getters / setters are amun_LuTorpedo's (after IsKindOf(LUTORPEDO_CLASSID)).
  Mapping: CTorpedo slot 28 SetSpeedSetting = SetBC (the depth), 30/31 GetRunLength/SetDepth = Get/SetStraightRun,
  32/33 = Get/Set128, 34/35 = Get/Set12C, 36/37 = Get/Set130; m_pTarget = CSimAmmo::m_pA0 (the STorpedoTarget),
  m_type = m_nType, m_fSpeed = m_fBC (the depth), m_nSpeedSetting = m_nC8, m_pSpeeds[i * 2] = m_pSpeeds[i].m_fSpeed,
  m_pWire->m_bActive = m_pSteer->m_b24, m_fSpreadAngle = m_fF0, m_fLegSpacing = m_f120; STube m_fAngle = m_vPos[2],
  m_fReload = m_fLoad, m_b2c = m_bLoading, m_fFlooding = m_fLaunch; CTubeSystem SetTubeSpeed = vf28 (the door),
  Solve = vf33, m_fAoB = m_fCourse, m_fMinRange = m_fDepth (ComputeFiringSolution's argument renamed depth, its
  1.5 floor s_minTorpDepth), m_fGyro / m_fGyro2 / m_fF12c / m_fF130 = m_fGyro[0 / 1] / m_fRunTime[0 / 1],
  m_storage = m_Banks. SubCmd's local "depth" (tdc->m_fParams[11 / 12]) and AimGun's f8 are the run time (runTime).
  CPHsieSensorsCalc keeps its raw reads (the test links it alone); its comments name the real members.
  sh3.order updated (CTDC ctor, GetTube, GetTorpedo, ComputeFiringSolution).
  V1, accepted (codegen only): AimGun (the spread stored through movss, same bits), DestroyMapViews (NavMap's
  globals placed in another order; the same arrays and lengths).
  Mission's names that the merge showed wrong, renamed (the user's decision; V1: no change, the callers' call
  targets only; sh3.order updated): CTDC::m_fTorpSpeed / SetTorpSpeed = m_fTorpDepth / SetTorpDepth
  (CMD_Set_torpedo_depth), SetTorpedoDepth = SetStraightRun (CMD_Set_torpedo_straight_run), SetTubesSpeed =
  SetTubeDoors, SubCmd::AimGun = AimTorpedo (CP_SUBCMD_AIMGUN = CP_SUBCMD_AIMTORPEDO), CheckTorpedoReload =
  FireGun (CMD_Fire_gun); ComputeFiringSolution's minRange parameter = depth in its declarations.
  m_fParams[stern ? 12 : 11] stays in index form (FITTED: sh3.exe's dead `add r,0Bh`); TDC.h names it the
  run time, m_fRunTime[2] in the union.
  - RestrictedRotation's controller 0x3657B05F (+0x158 an object), ShocksCollision's collision / explosion
    event (data +0x30 / +0x3C / +0x44) and a runtime instance's +0x28: no class recovered yet.

Per-TU views of sh3.exe that describe a class with a header (done, V1: no change): Menu.cpp and
CPStieblerSim.cpp read CGame; Dials.cpp reads CGameSim / CGameInfo; CPPatrolGrid.cpp and CPWolfpack.cpp
read CMisUnitsConfig, CGameInfo and CUnit; gameinfo.cpp reads CPlatform (the tonnage sums add
m_fRenown, as the original); NavMap.cpp's input cast goes through GameInput(); RadioReports.cpp and
SoundSM.cpp read CMisUnitsConfig (its m_n34[10] got the report counters' names) and CMission;
PeriscopeView.cpp reads CTDC, the contacts' CPlatform and CGameSim::m_water; CampaignRadioMessages.cpp
and MisUnitsConfig.cpp read SimData's CRandomUnitGroup / CRandomUnitGroupInst / CRandomUnit and
CCountry / CClassRoster / CPlatform; MisFight.cpp reads CAirGroup / CAir / CLoadout; PageTorpedo.cpp /
PageShell.cpp read CPageBarracks, PageMain.cpp CPageSingleMission.

Views that stay in sh3.exe:
- objects of SH3Sim and the .act plugins, which have no sh3-side header: the submarine's weapon /
  tube states, the dials' views, the aircraft / detector / crew-unit controllers, movietex;
- SimData's CAirSquadron (internal to Equipment.cpp);
- NavMap.cpp's SSelectionViewV / STubeOffsetsV: including TubeSystem.h there changes
  DestroyMapViews's code (a static's place), so the view stays;
- the views passed to IsAirWatchDark / GetAirBaseSide: their types are in the decorated names.

The same pass over the DLL modules (done, V1: no change):
- SH3Collisions: SH3CollisionEffects.cpp, Explossive.cpp, TerrainCollider.cpp, ShipDamageState.cpp,
  SinkingEffects.cpp and DamageEffects.cpp include ColisionableObject.h. Their copies of IExplosive,
  IHitListeners, CCollisionFx, CMoveConstraint, SRayHit and ColisionableObject go, and so do their views
  of SColPair, STerrainHit, SRayHit, CRigidBody, TListNode and ColisionableObject. CCollisionFx gets its
  statics; CRigidBody's slot 31 is named ApplyTorque.
- Kernel.h: sCamera's +0xF0..+0xFC are named projX / projY / projZ / projZOffset; its client view names
  lights / nLights; the client sLight names color / lit / diffuse. Particles' sLightView goes.
- SH3Sim/SimInline.h includes <math.h>, and EnvSim/SEnvMgr.cpp includes Modernization/FloatState.h
  (vc71-check failures that a full recheck exposed).

Views that stay in the DLLs:
- Particles' sCameraView and EnvSim's FastGenView: through the real class (sCamera,
  FastParticleGenerator) the functions allocate registers differently (BeforeRender; FastGenSpeedControl::Action).
- The views of classes that live in a .cpp:
  - SH3Sim's units and ammunition;
  - Multiplayer's IMaster / CReplay* (Master.cpp);
  - SH3Collisions' collision manager, StaticObject's grid and SH3ZonesProps' CZoneType;
  - the other DLLs' controllers (CHydroV, CEffectCtlV, the cannon views).
- SH3Collisions' zone classes (done, 1b7edb62 and 0531ca92; V1: no code change).
  - SH3ZonesCtrl.h now holds DamageEffects.cpp's full CZoneState, with m_pZone a CZone.
  - CZoneShape and the views CZonesMeshV / CZonesCtrlV / CZoneStateV / SZoneStateV / SZonesV are gone.
  - Names settled:
    - CZone +0x14 is m_pLinkTo (an object property);
    - CZonesCtrl +0x34 is m_nCargo;
    - CZoneState +0x5C is m_fDelta, the pending damage (ColisionableObject.cpp had called it m_fFlood).
  - The sphere radius is read through ZoneShapeData (the raw floats at +0x1C): through CSphereZone's second
    base, CZoneState::Update's code differs.
  - Renamed by the parameter types (accepted): DamageEffects::Explode(CZone *) with its static's helpers,
    and DamageEffects::Sink(float *, CZonesCtrl *).
  - CZoneTypeV stays: SH3ZonesProps.cpp's CZoneType has no header, the two TUs' views disagree on most
    names, and CZoneState::GetType returns it.
- Multiplayer's CSessionDesc (done, da8c5cd0; V1: no change). It had three definitions (Client.cpp,
  SessionInfo.cpp, IcfFolds.cpp) with different layouts; they are reconciled into Multiplayer/SessionDesc.h.
- The remaining Multiplayer duplicates (done; V1: no change):
  - SPlayerId: one definition, in Multiplayer/PlayerId.h (bc0e6d85). It was in Client.cpp, SessionInfo.cpp
    and IcfFolds.cpp; the header has Client.cpp's names and types.
  - SSessionInfo and CSession: one definition each, in Multiplayer/Session.h (bc0e6d85). They were in
    SessionInfo.cpp and Lobby.cpp; CSession also in IcfFolds.cpp.
  - SServerInfo: one definition, in Multiplayer/ServerInfo.h (a53c2113). It was in SessionInfo.cpp,
    Master.cpp and Pages.h.
  - IcfFolds.cpp includes Pages.h for CPageRecord, SPagePlayer, SPageSession and CPageBase (a53c2113).
  - Kept: Master.cpp's views of CPageBase and the four page classes. Pages.h defines CPageBase::GetPage
    inline, so including it inlines GetPage into Master::SetMode (and changes Master::Action); the
    original calls it out of line (0x1000c0b0).
  - Pages.h's views and the Multiplayer classes they copied (done; the user chose full unification with
  casts):
  - Struct views (43a9380a; V1: no change):
    - SLobbySession is CSession.
    - SClientPlayer is SPlayerId.
    - SRemoteSession / SGameData are in RemoteSession.h.
  - Headers moved out of the .cpp files:
    - Lobby.h (1fa2f601): ILobby, CLobby.
    - Client.h (f4cadd65): CClient and its interfaces.
    - Lobbies.h (60673b5d): IRemoteLobby, CLobbyRemote.
    - Replay.h, Master.h (IMaster), FileTransfer.h (IGSDownload) (ab60c537).
  - Copies these replace: Pages.h's interface views, PageModes.cpp's five views, FileTransfer.cpp's
    IClientPlayers, and Master.cpp's CLobby, CClient and replay class copies. Where the views' types
    differed, the call sites have casts.
  - V1 differences, accepted by the user:
    - Renames: the page helpers GetLobby and GetRemoteLobby, and CPageModeB::Sync (retyped parameters).
    - CClient::IsConnected / IsJoined return bool, as the pages were compiled against.
    - Request5: a register swap.
    - Fix: Master::CreateClient allocates sizeof(CClient) = 0x3B0 (was 0x3A4). Since stage 2 (MP-106,
      c686f1c0), CClient::Disconnect clears m_nStabWaitStart[3] at +0x3A4, 12 bytes past the old block.
  - Kept, with reasons:
    - Master.cpp's CPageBase / page-class views: Pages.h inlines GetPage; the original calls it out of line.
    - (Was kept: Master.cpp's CLobbyRemote view. Resolved: GSLobbyRemote.h's IGSRemoteCallbacks slots 0-3
      and 5-8 were pure, so CLobbyRemote was abstract and our vtable had _purecall where the original has
      the SDK's message handlers (0x10012820...). They are now declared with the original's argument sizes
      and stubbed empty in GSLobbyStub.cpp. Master.cpp uses Lobbies.h.)
    - (Was not looked at: Master.cpp's CGameServer view. Resolved: CGameServer, with its list template and
      items, moved from GameServer.cpp into GameService/Source/GameServer.h; GameServer.cpp keeps its line
      numbers with #line 194. Master.cpp includes it. Accepted V1 difference: Master::CreateServer passes its
      int arg to the real Init(bool, bool) as arg != 0, where the original pushed the raw int. The only
      callers pass 0 or 1. Master's slot 3 'Action' is CGameServer::Close, which is the per-frame poll
      despite its name: a rename candidate.)
    - (Was kept: the ID-manager views, Pages.h IIDManagerFlag / IIDManagerNet, PageModes.cpp IIDManagerWalk,
      MultiplayerShared.h IIDManagerServer. Resolved: IMessageNet.h has one IIDManager slot list, the DLL
      view's names and types, for MessageNet and its clients; the client view's int placeholders are gone.
      The views go; callers use the real slots: Reset, SetNumWorlds, SetTraceFile, CloseTrace,
      SetLocalMachine, SetServer, IsServer, GetNumWorlds, GetNextID (Multiplayer, SimData, EnvSim
      SEnvMgr.cpp, game/scene.cpp). IIDManagerFlag's "GetFlag" was GetLocalMachine, so CReplayMux::SetFlag /
      GetFlag / m_bFlag are SetMachine / GetMachine / m_nMachine (unsigned char). The vc71 byte checks
      (263 TUs) are unchanged. Accepted V1 difference: GetLocalMachine returns unsigned char, as in
      MessageNet.dll (only al), not unsigned int. Its two callers (CReplayWriter::SendNetChunk,
      sh3.exe CPageNetSync::SendText) now load the slot into eax and call eax.)
  - Renames (done at the user's request; V1: the renamed functions are instruction-identical, the other
    changes are names only):
    - IMaster's crossed replay names: CreateWriter / CreateReaderA/B -> CreateReader / CreateWriterA/B,
      and the same for Has* and Release*; Master's m_pWriter / m_pReaderA/B -> m_pReader / m_pWriterA/B.
    - NewConfig / DeleteObject -> CreateDownload / ReleaseDownload, typed IGSDownload* (the pages' casts go).
    - DisconnectClient -> GetClientCallback.
    - GetCurrentPage returns IPage* (Master's m_pPage too).
    - CReplayReader::GetN804C / m_n804C -> GetSeed / m_nSeed.
    - CGameServer's slot 3 Close -> Poll.
  - The session seed (was read as *(unsigned int *)(GetSession() + 1)): PageNetSession.cpp reads
    CClient::FromSession(sd)->m_nStartParam (Client.h; GetSession returns &m_Session). V1: no change.

**C6 report (in progress, 2026-12-13).** The CrewData overlay, step 1: the pages use gameinfo.cpp's crew globals.
- SH3/CrewData.h's CCrewData (laid over 0x56e720-0x5fd91b: a link alias in the VC7.1 build, a view from g_CrewRanges
  in VS2022), CFloat6 and CCrewMode go, with SH3CrewDataView and recipe.json's g_CrewData alias. Every member was one
  of gameinfo.cpp's globals: PageBarracks.cpp's 537 address-named uses (g_56f100 .., g_5fcdfc .., g_Crew) are the
  gameinfo names (game/gameinfo_decls.h, already in the Pages' GameShared.h); g_CrewData.modes is g_submarineCfg;
  CFloat6's v[0..5] are SFatigueCoef's m_regular[2] / m_specific[2] / m_badWeather[2]; the view's f_56f2f8[10] is
  g_crewExperience[9] (every [grade + 1] read is under grade < 8). CareerUtils.cpp / CampaignUtils.cpp lose their
  #defines (the names were gameinfo's already). The two counters 0x5fd30c / 0x5fd310 had each other's names in
  gameinfo.cpp ("sic"): g_crewWoundedCount / g_crewLostCount now (the page's m_28 / m_2c mirrors; gameinfo's one
  read is their sum). g_5fd918 is g_CrewPoolSel (declared in CrewData.h with the pools); g_gaugeRecord2 is declared
  in gameinfo_decls.h. CrewData.h keeps CCrewRange (+ g_CrewRanges / g_CrewRanges2, declared once), SSlotPos,
  CCrewQuota, CCrewPool. The grouped .bss sections in gameinfo.cpp stay for now (step 2: are they still needed?).
- V1: sh3.exe 73 functions changed, every one codegen-only (memacc.py: the same globals stored, as often, and read,
  the crew globals compared by their offset in gameinfo's group; call_seq / float_ops read through): the counters,
  campaign mode and ranges no longer reloaded after crew-record stores (PrepareCareerStart keeps the counts in
  registers, no call in the loop; the same values stored as often); exclusive branches' calls merged or split
  (CheckCareerStart / CheckCampaignDate's six message boxes, Action's BarracksShowSel ShowCrewDetails, UpdateCrew's
  UpdateItem with `g_CampaignMode != 3 ? 0x40 : 0x7a`), MarkPromotions' cross-jumped experience tests laid out
  differently (one test per record on every path); memory operands taken through a register or pointer (comiss
  g_PlayerRenown, divss g_crewExperience, addss g_itemTrainTime); renumbered switch tables; UpdateCrew copies a
  gauge float to g_gaugeRecord2 with an integer mov (the same 4 bytes). The other images: no change. Suites SH3,
  game/*, Stability, sh3commands pass on both toolchains (test_cp_tycho as before).
- Step 2a, the quota views: g_CrewQuota[m].cat[k].count, g_CrewLimits[m * 12 + k].first and CampaignUtils's QUOTAZ(s12, k, 1)
  are all g_crewSlotPos[m][k].y (94 sites; the views read the table from its first .y on, 0x5fd6b4); QUOTAZ(s12, r, 0)
  read one int before it, g_crewSlotPos[side][r].x (kept: the original reads .x there). CCrewQuota and the defines go.
  V1: sh3.exe 3 functions, codegen-only: ArrangeCrewForSide reads the same entries through a base register (side *
  0x60) and stores its constant g_CrewRanges2 bounds earlier (independent stores, no call between), FindFreeCrewSlot
  the same indexing, HireCrewAsk adds its two terms the other way round.
- Step 2b, the other address views: gameinfo.cpp's g_5f5fc8 (SCareerMedals, one struct for byte matching: a 72-byte
  array at a non-8-aligned address) is two globals, g_daysAtBase and g_awardedMedals[9] (own grouped sections 045 /
  045a, same line: gameinfo.cpp has __LINE__ users); the #define views in gameinfo.cpp / gameinfo_decls.h and in
  CampaignUtils, CareerUtils, PageCareerNew, PagesK_ext.h go. PageLoadCareer's g_SubTypeNames (g_BoatNames + 6) is
  g_BoatNames[c][v] + 6 (the name without "SSType"). g_UboatTypes and g_5fd854 / g_5fd858 survived only in comments.
  src/tests/SH3/check_sh3_layout.py drops its overlay-offset check. memacc.py: --by-symbol, --alias OLD+OFF=NEW.
  V1: sh3.exe 9 functions, names and addresses only (g_5f5fc8 -> g_daysAtBase; the group's later globals moved by
  4 / 8 bytes: the medal array aligned on its own); memacc --by-symbol with the two aliases: the same globals
  stored and read. Suites SH3, game/*, Stability, sh3commands pass on both toolchains.
- Step 3, the crew records by member: SCrewRec and g_crew move from game/gameinfo_decls.h into game/CrewRec.h (it
  includes it), so the patch and debug code can name the fields: CPStieblerCmd.cpp's CountSurrenderExcluded (was
  r + 0x38 / 0x58 / 0x50; the morale is still compared as an integer, as the patch does), StateDump.cpp's DumpCrew
  (the same keys and values), CPHsieCore.cpp's Saved() (&g_crew[1]; HsieSaved stays the documented H.sie layout over
  record 1). V1: PASS (no function changed). Suites CommunityPatches (test_cp_tycho as before) and Stability pass.
- Left for C9b: gameinfo.cpp's grouped .bss sections (SH3_GI_BSS), which keep the 1.4b order of its globals. They
  existed for the overlay; removing them moves the layout, so C9b first checks that no read runs past an object's
  end into the next (the recruit pools' twenty-pool extent, g_crewIdentity, the H.sie block in crew record 1).

**C6 done** apart from V3 and the user's in-game check of the crew screens (the after-C6 milestone). V3 compares the
cleanup's start (build\v3_before, 665cc257) with the current build: a new career started the same way in both
(the crew is generated through the random generator: RandomLog and the state dump's crew records cover it).

**Milestones with the user** (in-game, the whole game, V3): after C3, after C5, after C6 (with the crew screens),
after C7, at the end.

---

**C7 report (in progress, 2026-12-13).** Step 1, the zero-trip loops and pin macros (all 11 sites): GI_SCS_PINS,
GI_RCF_PINS (gameinfo.cpp), PB_SCD_PINS, PB_UO_PINS (PageBarracks), MG_DL_PINS (MapGrid), UA_FL_PINS (PageUboatAces),
PA_SE_PINS (PageAcademy), SeaFFT.cpp's and TerUtils.cpp's brace-line loops, Platforms.cpp's and RandomUnits.cpp's
inline pins. Each #define line is a one-line comment (line numbers kept). V1: 6 sites identical (the float ones:
SeaFFT, TerUtils, MapGrid DrawLabels; SimData.dll unchanged); sh3.exe 3 functions, codegen-only: ReadCareerFile and
SaveCareerSection (register and addressing choices, 1479 -> 1475 / 1600 -> 1604 instructions), StartExam (two
registers); memacc, call_seq and float_ops the same. The FUNCTION: lines still narrate the pins: C9.
Step 2, the dead locals and stores: PageUboat Message's 620 dead locals, gameinfo.cpp's GiPadA / GiPadB (3,580
dead stores in Serialize), ResetPatrolState's memset local none[6] (back to the loop that clears m_reported). V1:
Serialize identical; 2 functions codegen-only: CPageUboat::Message (addressing registers), ResetPatrolState
(m_reported cleared from eax, zeroed by the xor at the top, instead of an immediate 0); memacc, call_seq, float_ops
the same.
Step 3, the pinned matches: ten of the twelve went with steps 1 and 2. CMapRuler::OnClick's search loop (written as a
first step plus a flag loop so that c2 merged it late) is a plain while loop. V1: 1 function, codegen-only: the loop
is rotated and the `a != 0` test before the deletes is dropped (the loop has already read a->next, in both builds);
the exits go to the same places. The last pinned match, CTargetTask::SelectAttackTarget, is step 4 (the CrewAI
copies). re/tools/data/pinned_matches/sh3exe.json is matching tooling: C10.
Found on the way, for a step at the end of C7: 15 `goto top` loops in 10 files (codegen-recipes item 6), some in
float code (Spherical, MisTDC, Sim).
Step 4, CrewAI.cpp's in-TU copies of AngleTo / BearingTo / RelativeBearing / CEarthCoords::DistanceTo (VC7.1 only;
the VS2022 build already used the one definitions): removed (line count kept). V1: PASS. VC7.1's /FORCE:MULTIPLE stays
in re/tools/build_exe.py and recipe.json until a full VC7.1 link shows no other duplicate (C10). V2 (quick,
`--ref build\cleanup_base\diff_quick --exact`, i.e. against the cleanup's start 665cc257): **276 functions, all
bit-exact**. Getting V2 to run took harness fixes: (1) run it with SH3_ROOT=E:\SH3\build\wt_mod,
SH3_UBI=E:\SH3\build\wt_mod\src and SH3_CLTMP_ROOT=E:\SH3\build\tmp, else the VC7.1 image builds read headers
through E:\ubi_projects (a junction to the main checkout); (2) src/tests/diff's sensors_test / sensors_stubs and
crewai_tdc / crewai_crew still used names C5 replaced (CSensorsObj, SSubController, CTorpedo, CTubeSystem, m_f8c ...):
updated, the torpedo as a test-local view of amun_Torpedo's layout; crewai_extra.cpp now gives both compilers the
AngleTo / BearingTo / DistanceTo bodies.
Step 5, the volatile floats (x87 float32-rounding devices): 64 of 68 removed in 23 files. Kept: ActionOrder.cpp
(section 3), the two inside stage-2 fixes (SEnvMgr's update loop, RestrictMovement COL-20: they make the loop end
under x87, and VC7.1 still builds and runs the suites), BumpMap's cv = (float)cos(a) and SH3ColManager
ImpulseBetween's j: without volatile VS2022 keeps the st(0) return on the x87 stack and multiplies there (fld /
fmul / fstp), which can differ from the SSE path, so they stay. Under /arch:SSE2 /fp:precise (no contraction) every
assignment to a float rounds, so the removal changes only memory traffic: V1 30 functions (EnvSim 4, Kernel 5,
Particles 3, SH3Controllers 4, SH3Sim 13, SH3Sound 1); float ops as a multiset the same in 15 (reorders), the rest
value-neutral by inspection: common subexpressions computed once (Float, SearchLightEffect, AIShip vf37, Ship vf40,
BirdCtrl), constants as memory operands or kept in registers (DepthCharge, SetWind, BumpMap), xorps zeroing
(Torpedo, BirdCtrl), Hydro's fabs before the widening, sVectorController::ComputeValue's 3-component loop unrolled
(the same per-component sequence), Airplane's clamps as maxss / minss (operand order checked: a NaN takes the same
value as the source's ?:). V2 quick exact: 276 functions bit-exact (it covers SetWind, RandomWeather, EvalY of these).
Kernel suites pass on both toolchains (MSAA test_ms_query:104 fails as at 665cc257). The P4 / P8 / P10 comments on
those lines still narrate the device: C9.
Step 5b, the integer volatile devices left: MissionEngine's MIS-11 counter (twice; `volatile` only kept 1.4b's
registers), AIFight Detect's two s_pSimMan re-reads, AIShip vf37's ordered m_p14C read. V1: MissionEngine 2, SH3Sim 3
functions; float ops the same (Detect compares with a 0.0 constant instead of a zeroed register), calls the same;
the pointer is read once instead of twice (the same value). Mission suite passes.
Step 6, the inlining directives: 177 `__declspec(noinline)` and 173 `__forceinline` (now `inline`) removed in 168
files, plus SH3Sim/SimRefs.cpp's `#pragma inline_depth` pair (a VC7.1 LTCG device). Kept: Kernel/Object.cpp's
inline_depth pair (section 3), and three that are values, not matching: MisFight_inlines.h ClampET (forceinline),
SdAmbient::SetVolume and Sim/Hydro.h's obj_Hydro::Update (noinline). Without them VS2022 kept a st(0) return on the
x87 stack and chained arithmetic on it unrounded (fsubr + fmul in amun_Bold::Update, fmul + fsubr in
SdAmbient::Action, one more in CRadarStation::DetectContact). Removing a hint changes no source semantics, so the
checks are build-level: V1 1,221 functions (inlining moves code); compare_image on all 28 images: exports and
vftables unchanged, 55 imports from kernel.dll / messagenet.dll dropped (header-defined members of exported classes
now inlined from the same header body: Transform3D(bool), sAutoPointer::Get, sAutoList::Link, SIDNet's operators,
...), every image imports the same DLLs in the same order; x87 arithmetic per changed or added function never up
except vf33 (SimTdcSolve inlined, the same four fmul-then-round sequences) and moves (SimRandExp out of line again:
its result rounded to float as in the inlined copies; SelectAttack / SelectInSights out of line); the others are
jump-table bytes after a ret. V2 quick exact: 276 bit-exact. All suites on both toolchains (test_cp_tycho:140 and
Kernel MSAA as at 665cc257).
Step 7, the `goto top` loop devices (codegen-recipes item 6: a top-tested loop whose body ends in a jump back to
the label before the loop): 14 of 15 written as plain loops (Spherical, MapTools 2, MisTDC, FileTransfer,
GameClient 2, GSLink, PageNetSession, PageLayout's macro (the mid-body jump is a continue), Language, input.cpp).
The jump re-tests the loop condition, so it is the loop's own next iteration. SH3Sim/Sim.cpp's is real control
flow (a goto search over the object and its parents) and stays. Files with __LINE__ users keep their line count.
V1: 10 identical, 5 functions changed (CSphericalMove::Message, CGSLinkService::Dispatch,
CGameClient::Poll_ReadTCPMessages, IEngLoader::MergeDatFiles, CMapRange::OnMove): float ops and the called
functions the same, the loops laid out differently.

**C7 done.** V3 (2026-12-14, the user: the same savegame at sea loaded in both builds, StateDump=1, MessageLog=1,
RandomLog=2000000; 6,000 fixed frames to the dump): every difference traces to a real-time input, none to C7.
- statedump_1.txt: equal but for the generator's next value and three units / groups whose waypoint and position
  differ (MissionEngine EvolveUnit's random Loop draw).
- RandomLog.log: from StateDump's fixed re-seed (Multiplayer.act) 1,241,753 draws equal in value and module (the
  offsets are each build's layout; before the re-seed the menu screens draw a real-time-dependent number). Then
  Sound.act CPlaylist::PlayNext (the music playlist, which picks the next track when the playing one ends by the
  sound card's play position) takes the draw on another frame; 71 picks in both. Every later draw shifts by one.
- MessageNet.log: received and delivered lines identical; sent lines equal but for the post time (the messenger
  clock runs from before the load, so it carries the load's real length: -0.49 ms in the second run), and from
  67.7 s the order of the periodic sends whose due time falls in that gap.
- SimDataIDs.log: identical with the heap addresses and return offsets masked.
Optional (the user's decision): StateDump could also fix the messenger clock at the end of the load and hold the
music playlist, so later V3 runs compare bit for bit.
V2 quick exact after every float-bearing step: 276 bit-exact.

**C8 (warnings), 2026-12-14.** Inventory at the start (both compilers, every TU of the VS2022 projects): VC7.1 /W3
366 unique sites (C4288 150, C4244 122, C4251 33, C4530 22, C4355 16, C4018 9, small groups); VS2022 1,442 (C4291
1,097, C4244 149, C4003 92, C4251 33, C5033 32, small groups). Steps:
1. The small groups (C4003 x92 via CP_OPTN, C4554, C4805, C4806, C4800, C4060, C4005, C4267, C4333, C4102, C4533,
   C4474, C4477): V1 EvolvePlayerRank and GetUnitTexture codegen-only.
2. For-scope (C4288, all 150 in gameinfo.cpp / PageBarracks.cpp): six `for (int x` loops over a same-named function
   variable now count with that variable, so both compilers bind every later use the same way (each resets it
   first); the career init's unreferenced `i, j, k`. V1 BuildQualPage register / order only.
3. C4244, 117 sites in 43 files: the cast exactly at the conversion point; `x op= e` with a double e written
   `x = (float)(x op e)`. mpglib (LAME-derived, 28) left. V1 3 functions codegen-only; V2 276 bit-exact.
4. GameServer / GSTrace include <stdio.h> on both compilers (C4273, a VC7.1 import-thunk device). V1 identical.
5. C4018 (5 of ours; atlrx.h's 4 are VC7.1's): reviewed for negative values (section 6 item 8), none needs a
   change; the conversions written out. V1 identical.
6. Section 6 items 4-7 (printf formats; the user's decision 2026-12-14). V1 the three call sites.
7. / 7b. The placement deletes for new(size, __FILE__, __LINE__) (C4291; the user chose the deletes over disabling
   the warning, 2026-12-14): global ones in EngOperators.h / Kernel.h, class-scope ones next to each class's own
   delete (ENVMGR_MSG, TMisNetMsg, CPlatformsInfo, CCampaignRadioMsg, DECLARE_SM_ACTION, SaveMsgTemplates, MisUnits,
   PageNetSession). V1 ~3,000 functions, all exception cleanup: unwind funclets and EH frames, constructors called
   out of line, identical branches merged, the new deletes folded with delete / delete[], 38 destructors calling
   Kernel's exported ~sController (the same header body). call_seq keeps every call sequence but those; x87chk no
   new x87 arithmetic; V2 276 bit-exact.
8. Section 6 item 2, WaterObject::Action's d[2] = 0 (C4700). V1 that function.
C4701 (VC7.1 /W4: 13 sites now): 10 false positives (the value is set on every path that reads it), game.cpp's
fixed since SH3A-32, Kernel Load.cpp's real (section 6 item 14). Left as they are (reasons): C4251 (STL members of
exported classes), C4530 (no /EHsc in VC7.1's builds), C4355 (`this` in initialisers, intended), C4595 (the inline
global operators: making them out of line changes every allocation site), C4996 (winsock's gethostbyname /
inet_addr: GameService, 3c), C5033 / C4244 in mpglib and LAME's headers (third-party). End of C8: VS2022 127 unique
sites, none of them a kind C8 fixes; VC7.1 105.

**C9 (names and comments), 2026-12-14.** Steps (V1 each; masked line numbers; renamed functions and globals paired
by their decorated names):
1. The line-number devices: 242 `#line`, 26 `@line` annotations, 6,697 `//` and 5,024 blank padding lines (ceb33081).
   V1 948 functions, line immediates only.
2. The matching narration in 712 files (b936c40b); `FUNCTION:` address lines kept (section 7 item 1). V1 line-only.
3. Matching-only code that emits nothing: pins, `*_BIND_*` macros, unread constants, dead declarations (9265cf3f).
   V1 GetIniFile's EH state and 14 funclets (codegen-only).
4. / 5. / 7. Placeholder members renamed where the meaning is shown by the code or a comment: SH3Controllers 18
   (85c9f1aa), 943 by six agents (202ef256), then a second look at the largest leftovers: CGameInfo 30, the page
   classes and menucontrols 115 (955aad8b). About 330 stay placeholders: union views of named members, members
   only zeroed / serialised, and those whose meaning would be a guess.
6. / 8. The address-named functions and globals: CMapGrid's 55 (named after their large square), the globals
   (g_zoneGaugeIdx, g_itemEquipIdx, g_dcCategory, ...; the alias macros removed), PageLayout's Update47c380 ..,
   IsAbove5fd854 .., Get5449ac (fd14cfbc, 1826dc08). Names that said otherwise than the code corrected:
   IsCampaignOver -> IsPlayerHullAboveWater, IsPlayerAtSurface -> IsPlayerSubmerged (it returns 1 submerged),
   Get1fea8c -> IsPlayerDetected, m_atPeriscopeDepth -> m_below15m, GameInfoSensor m_isSub -> m_isShip,
   CGameInfo m_1fea60 (commented "fatigue") -> m_oxygenUsed.
9. The vfNN virtual slots named after the real method in that slot (the implementing class in our sources, slot
   by slot; no 1.4b image exports or imports any of these names): CTimeComprManager (DoCommand, SetFrameTime,
   EndFrame, Add / RemoveListener), CManagerInit / IInit, IObjectCreator::OnUnRegister, CGameServer's callbacks,
   wpn_SubTorpedoSys (StartTransfer .. SolveTDC), wpn_Cannon, the SH3Sim unit hierarchy (ComputeForces,
   UpdateEngines, GetNoise, ...), cmdr_AI* (Scan .. CheckDamage), CSMOwner (IStateMachine's order). Left: the
   game-service SDK callback views (third party, empty bodies) and slots nothing shows the meaning of. re/'s
   symbol lists (sh3.order, dll_check, func_eq, ut_icf_want, test_float_restore) follow the 131 decorated pairs.
   V1 PASS with the pairs; vftables compared before / after (VC7.1, 545 TUs): no slot moved. V2's stored column
   re-stored (its case blob holds the symbol names): every one of its 1,272,039 outputs equal to the old column.
Section 6b's devices already carry their reason at each site. Kept: the unreferenced data g_53d2d0, g_528f68 /
g_528f70 / g_528fc8 / g_528690 (they hold the 1.4b .data layout: C9b); the two CDial classes (Menu/Gui/Dials.h in
sh3.exe, SH3Controllers/DialCore.h in the act: the same Ubisoft Gui code at two versions, never in one TU).
Found on the way (names, not behaviour): CSession's m_bStarted / m_bLocked look exchanged; CPageCaptainLog's names
look wrong; CPageLoadCareer's m_load is 0x17000002, which its header calls "delete"; g_itemEquipIdx (0x566960) is
read in seven functions but no store to it was found in sh3.exe (by absolute address; the constructor's copy fills
only the 200 bytes before it).
The suites: the runners and re/tools compiled the main checkout's sources when run from a worktree (hardcoded
paths, the toolpaths default, the E:\ubi_projects alias). Fixed (51974a50, 4c57f453, e17658cb, f57a64c9); the earlier
"suites pass" lines of C1-C9 did not cover this branch for those modules (V1 / V2 did). Run on this tree they found
the C7 step 6 regression (section 6 item 15) and three VC7.1-only rounding drifts, now counted as known and printed
(K3 EvalY, K7 EvalY, K1 float-array Reset: 1.4b stores inv as a float at Kernel.dll 0x10005b97, as VS2022 does).

**C9b (the VS2022-only devices), 2026-12-14.**
1. The `#if _MSC_VER` blocks (77): three were VC7.1-only matching devices and now use one form on both toolchains
   (5be502f4): CTDC::Destroy defined on both (recipe.json's alias to ~CTargetPtr goes), the lobbies' Reset by
   vector swap, MPStream's MP_READINT_INLINE. The rest are real toolchain differences and stay while VC7.1 compiles
   (section 5): brace-initialised static member specialisations (VC7.1 has no `{}`), ENG_NO_IMPLICIT_MOVE, the CRT
   print formats (MSVCR71's text in data files), SSE2 rounding, ATL 14's missing atlrx.h, the CRT init section,
   D3D SDK constants, SeaFFT's movaps alignment, the PCH opt-ins, `_MSC_VER > 1000` include guards.
2. The SH3_STL_PAD pads (35 uses, 21 files) removed (57444357): an audit of every padded class and every class
   containing or deriving from one found no fixed-offset, view, literal-size, property-table or serialisation
   dependency left. V1 443 functions, all displacement shifts by multiples of 4 or the codegen they bring
   (TListModel's Row 0x24 -> 0x20); V2 276 exact; suites as before. The `// +0xNN` comments keep the 1.4b layout.
   V3 still to do.
3. The port's link devices: already gone from the VS2022 projects (gen_projects.py leaves out the .def files,
   /FORCE:MULTIPLE, the alias filler, the implibdata libraries and the Placeholder*.cpp TUs); what is left of them
   is VC7.1 recipe data in re/ (C10).
4. Layout-holding data (the user's decision, 2026-12-14: no out-of-range reads, then no layout to hold). An audit of
   the 74 grouped globals found 21 accesses that could leave their array (most with modded or broken data; BalanceGive
   and the officer drop on post 12 also in play). Step 3 bounds them all (the Stability fixes among them now always
   on; FixMissingAmmoTable retired, its 0 was the overread); step 4 drops gameinfo.cpp's SH3_GI_BSS group and the
   unreferenced g_53d2d0 / g_528f68 / g_528f70 / g_528fc8 / g_528690 (g_gridRowStep is never read at [-1]).
   V1: the edited sites, plus end-pointer symbol names; V2 276 exact; suites as before. V3 with step 2's.

**C10 (the re/ tooling), 2026-12-14.**
1. The VC7.1 recipes' devices (5669305c). The 29 `Placeholder*.cpp` files (31 recipe entries), the name-only
   `.def` (4 .act), `/OPT:WIN98` (4 DLLs), sh3.exe's empty alias filler and `/FORCE:MULTIPLE` are gone from the
   tree and the VC7.1 recipes. A full VC7.1 sh3.exe link without `/FORCE:MULTIPLE` shows no LNK2005 and no warning.
   **Differs from section 2 / 2.4**, which kept the import-keeping Placeholders (`g_GSSdkKeep`, CameraBehavior
   Placeholder2) for DLL load order. All 27 VC7.1 DLLs were built at HEAD and after, and no image gains or loses
   an imported module. Only Multiplayer.act loses 12 names from DLLs it still imports (MSVCR71, WS2_32), so load
   and init order cannot change. CameraBehavior's CameraManager.act import comes from real code. The VS2022 images
   never had the Placeholders. GameServiceSDK's GSRealloc, GSCopyString, GSFatal and GSParseSection, which only
   the table referred to, are now unreferenced in both builds (dead code, left in place).
2. The build library and the archive. `re/tools/buildlib.py` holds the compile and link steps the builds took
   from the matching tools: sh3match's TU compile (find_build_json, tu_flags, compile_tu), ltcgmatch.compile_gl,
   build_cp's parallel compile (compile_many), the resource compile and relink.run_link. build_exe, build_dll,
   build_kernel, third_party and the native suites (src/tests, vs2022.py) use it. Other changes:
   * build_all_dlls's MATCH / FUNC-EQ / DIFF columns go (progress.py; no re/progress on this branch).
   * check_dll keeps the report reader (select_reports) for emucheck and the harnesses.
   * build_dll's `--audit` goes (kernel_audit.py stays as the k4emu harness's library).
   * sh3.exe's resource object loses the @comp.id patch (Rich header only).
   * recipe.json keeps only members, cmdline and libs: the recorded link's section order, flags, timestamp and
     Rich data go, with sh3.order, thunks.txt, pull_refs.json and expected.json, to the archive.

   Moved to `re/archive/` (git mv, about 1,020 files): re/docs, re/layouts, re/experiments except fpmeasure, p9, k1emu
   and k4emu (test_float_restore and test_emucheck run them), 72 of the 88 re/tests files, 445 of the
   471 re/tools files outside data/ (the old README among them), and the data pinned_matches, func_eq, bogus_starts and extra_starts. 27 tools stay
   (re/tools/README.md, new). re/archive/README.md points to tag v1.3 for running the archived tools. Path
   mentions of moved files are rewritten in the rest of the tree: comments in 170 source files (no code), the
   docs and .gitignore. This workplan keeps its paths as written.

   Checks:
   * VS2022: the projects did not change (gen_projects --check), so V1 has nothing to compare.
   * VC7.1: sh3.exe built through buildlib has the same size and imports as before. All 27 DLLs built, with the
     same check_dll results as after step 1.
   * re/tests: all 90 kept tests collect; the quick ones pass.
   * Suites (both toolchains): 41 runs, 1 failure, the known test_cp_tycho. V2 (quick, exact): 276 PASS.
3. Found:
   * **build.ps1's DLL step fails at HEAD, since C3.** 20 of the 26 DLLs FAIL check_dll on imports alone, and
     build.ps1 stops on any FAIL. The cause is Kernel / property import drift: the cleanup's removed defines
     change which inline members are imported, e.g. `??_7sAutoList@@6B@` extra, `??0Transform3D@@QAE@_N@Z`
     missing. No export changed (the steps' checks). A decision for the user: accept import differences between
     builds of our own DLLs in check_dll, or refresh the reference.
     **Decided (the user, 2026-12-14): reported, not failed.** check_dll now fails only on an imported DLL the
     original does not import (load and init order); differing names are listed with their counts. All 27
     VC7.1 DLLs PASS, none imports a new DLL; build.ps1's DLL step runs through again.
   * test_statedump.py and test_stab_switches.py had failed since C9 / C9b step 3 (#line asserts; SH3A-20's
     retired switch still in GAMEPLAY_FIXES.md's table): fixed in b40bc9c0. They are not in run_all.py.

**Closing the cleanup (2026-12-14).** The 3a comparisons rerun after the cleanup (STAGE3_PLAN.md 3b), full size
(200,000 samples, 2,000 cases), the images of 8f85c1f7 (C10 changed no VS2022 image):
* against 1.4b (the frozen VC7.1 column build\vc71_ref\full, the 3a / 3b pass rules): 276 functions, 270 PASS (155
  listed exceptions), 6 KNOWN DIFF, 0 FAIL, as at the cleanup's start (b52efa6f);
* against the cleanup's start (build\cleanup_base\diff_full, --exact): 276 PASS, bit-exact.
The stored full columns (and vc71_ref\quick) still had the case hash from before C9 step 9; the case blob regenerated
with the old ?vf33@wpn_SubTorpedoSys@@ name hashes to the stored value, so their outputs stand and the manifests
take the new hash (the old one kept in ref.json). 

**V3, the end milestone (2026-12-14, the user): the cleanup's start (build\v3_before, 665cc257) against the
cleaned build (build\vs2022\Release, 8f85c1f7); a new mission, StateDump=1, MessageLog=1, RandomLog=2000000.
Nothing observable moved; every difference traces to a real-time input, as at the C7 V3.**
* RandomLog.log: from StateDump's fixed re-seed (53483344) 1,160,322 draws equal in value and drawing module; then
  Sound.act CPlaylist::PlayNext (the music playlist, which picks the next track when the playing one ends by the
  sound card's play position) takes its draw on another frame; 71 Sound.act draws in both. Before the re-seed the
  WinMain seed is the clock's.
* statedump_1.txt: 96,786 keys, 12 differences, all downstream of that draw: the generator's next value, group G19's
  waypoint and position (EvolveUnit's random Loop draw, as at C7), group G129's randomly chosen ship (Medium Cargo
  / Small Freighter). statedump_ini.txt: only FixMissingAmmoTable, retired in C9b step 3.
* MessageNet.log: received and delivered (6,033 each) identical; sent, with the post time masked (field 0 is the
  post time; the messenger clock carries the load's real length, -0.05 s), the first 1,500 equal and in order,
  then the ship commands that follow the shifted draws.
* SimDataIDs.log: 40,952 lines each, identical with the vftable addresses masked (all six SimData vftables 8 bytes
  lower in the new image).
* vs\compare_image.py, each of the 28 images before against after with both maps: no export, vftable or data
  difference. 20 images lack imports the start had, 42 in all, of 7 members: Kernel Transform3D(bool) and
  sAutoPointer::Get, MessageNet SIDNet's constructor, operator=, IsNil and SetNil, and sMaterial::GetColor (Utils).
  C7 step 6 dropped their noinline, so callers inline them; each inlined body is the DLL's own (section 6
  item 15 for Kernel; SIDNet's are IDManager.cpp / DefaultIDManager.cpp's, memberwise operator= in both views;
  GetColor copies the same 16 bytes at +0x2C, colorVec / colorQ). Codegen only.

**The cleanup (C0-C10) is done.**

## 5. The VC7.1 build during and after the cleanup

Until now this branch's VC7.1 build was the 1.4b reference of the suites and of `run_diff.py`. The cleanup removes
the devices that make VC7.1 reproduce 1.4b (pin macros, dead locals, emission-order inlines), so from C2 on that
build would drift from 1.4b without showing it. Therefore:

* **Frozen reference (C0):** before the first cleanup commit, the VC7.1 images, drivers and objects that
  `run_diff.py` and the native suites use as the 1.4b column are built once from the starting commit and kept
  (`build\vc71_ref\`, with `BASE_COMMIT.txt`); `run_diff.py` reads its reference column from there. The original
  binaries remain the evidence for 1.4b behaviour; the frozen build stands in for them where a harness needs code.
* **VC7.1 keeps compiling** during the cleanup (nothing in C1-C10 needs more than C++98 plus what VC7.1 accepts), so
  the native suites still run on both toolchains. It is dropped only when a change needs a newer compiler, with the
  user's decision.
* No merge: `SH3-Premodernization-Cleanup` stays as it is. v2.x fixes still to come from SH3-Premodernization are
  best ported before C4 / C5 (renames and restructured classes make later ports manual).
* WP10's VS2022-only warnings (`/Zc:strictStrings`) follow C8.

---

## 6. Found on the way: behaviour changes (listed, not done)

Each needs the user's decision. **Decided 2026-12-08** (the user, on Claude's recommendations): the decision follows
each item. The fixes are commits of their own (in C8 unless noted), each diff shown to the user before it is made.

1. ~~gameinfo.cpp's Flotilla year-row search reads an uninitialised `i` (for-scope binding) in the VS2022 build~~
   fixed (0f946bec).
2. WaterObject.cpp:239: an uninitialised `d[2]` reaches the water shader (constant c[11][2]). **Fix, after a check:**
   the stack garbage already differs between VC7.1, VS2022 and x64, so nothing faithful is left to keep; find in the
   original binary what 1.4b's stack held there (usually a value left by the previous call) and initialise `d[2]`
   to it. Rendering only.
   **Done (C8 step 8):** 1.4b reads [esp+0x10] (0x501f65), whatever the previous call at that depth left; c11.z
   is read by neither water shader (c11 goes to oT0.xy and oT3.xy), so d[2] = 0 changes nothing visible.
3. ~~PageCareerHist.cpp:111 / :113: the career history's status text never shows~~ done since v2.2 as
   `FixCareerStatusText` (switched).
4. PageBarracks.cpp:7614: `sprintf(..., "\n\n\n", buf)`: the training-time text is never shown. **Check first:** the
   format is no longer at that place on this branch (2026-12-08), v2.2 may have reworked it; if still broken, a
   switched category-B fix like `FixCareerStatusText`.
   **Done (C8 step 6):** not broken: the time shows in the middle column; the third column's sprintf only pads the
   rows. The unused argument dropped (same output).
5. Submarine.cpp:1119: `"Power: %.1f%, %.1f"`: `%,` is invalid (MSVCR71 prints it; the UCRT may abort); a debug
   overlay. **Fix:** write the text MSVCR71 printed (`","`), so the output stays the same.
   **Done (C8 step 6).**
6. MapGrid.cpp:208: `%.1f` given two ints (an OutputDebugString message). **Fix:** cast to `double`.
   **Done (C8 step 6).**
7. MiniDumper.cpp:245: `%p` with `NULL` (wrong on x64 only). **Fix:** `(void*)0`; 3c needs it.
   **Done (C8 step 6).**
8. The C4018 signed / unsigned comparisons, where a negative value can occur. **Review in C8**, the list to the
   user; fixed only where a negative value is reachable and breaks something.
   **Reviewed (C8 step 5):** no negative value breaks anything; the conversions written out.
9. The C4701 sites that really read garbage. **Review in C8**, the real ones to the user (as item 2).
   **Reviewed (C8):** one real site, item 14.
10. PeriscopeView.cpp's `min` replaced by the standard one (NaN and tie behaviour). **Keep** the own `min`.
11. Dropping the phantom imports (Multiplayer, CameraBehavior): DLL load dependencies. **Keep for now;** revisited in
    3c, when the ubi.com GameService code is replaced or rebuilt for x64.
12. ~~The remaining float differences from the original 1.4b binaries~~ **closed:** superseded by the accepted SSE2
    drift (STAGE3_PLAN.md, 3b float model).
13. **x64 blockers (3b, before 3c)** found in C4: pointers kept in `int` fields, cut to 32 bits on x64. SH3Sim
    SubTorpedoSys.cpp: STorpTube's +0x08 (`m_n04[1] = (int)&flag`, the tube's blocked flag), +0x20 (the room,
    `(CSimAttached **)&m_n20[0]`), +0x24 (`m_n20[1] = (int)type`, the torpedo type); STorpBank's +0x18
    (`m_n18 = (int)t`, the tube being loaded; SIM-106's STAB_SEL) and the bank / reserve arrays read as `int *`
    that hold torpedo types (`a[j] = t->m_n20[1]`). **Fix in 3b:** typed members (pointers), with the int
    compares / serialisation of the float fields kept through explicit casts; V1 per function, V3. Found in C5:
    CMisUnitsConfig::GetPlayerPlatformValue (MisUnitsConfig.cpp, 0x4b8d60) returns CPlatform::m_szInterior, a
    pointer, as its int (callers test it for nonzero). Generally,
    every offset literal left after C5 (macros, raw reads, property offsets not yet `offsetof`) is wrong on x64
    for a class with pointers before it: 3c needs them all gone or checked.
    **Done (2026-12-16, tests5/x64_block):** STorpTube's m_pBlocked / m_pRoom / m_pNext and STorpBank's
    m_pLoadingTube are typed members (the float fields keep dword views m_n04 / m_n0C / m_n28 for the int
    zeroing, saving and the 1.0f compare); the storage places are `amun_Torpedo **` (a torpedo type before Init:
    TorpTypeOf / TorpTypeSlot, also in PageTorpedo's InitRoom; RadioReports reads the reserve typed); the same kind
    found on the way: wpn_SubTorpedoSys::m_pEjectEffect (was the int m_nEjectEffect holding the property's object)
    and the .sim properties' offsets / element sizes (now offsetof / sizeof). GetPlayerPlatformValue returns
    `char *` (scene.cpp lost its cast). x86: the same layout (asserts, LAYOUT_TABLE.tsv) and code: V1 of every
    VS2022 image: one function register-swapped (CRadioReports::SendPatrolReport's vectorised count), the rest
    identical; VC7.1 sh3.exe / SH3Sim.act: stack-slot / register permutations only (CRadioReports::OnPatrolEnd,
    CGameInfo::QueueMessage, CPageNavalAcademy::Message, CPageVideosettings::Message, obj_TurretClass's ctor). The
    saved form is unchanged (SerializeState writes types and tube indices). Tests: layout/test_x64_blockers.cpp
    (x86 both toolchains + x64), layout/test_x64_platformvalue.cpp. Left: CSimSubTorpedoNet::SerializeState's
    `int &u = *(int *)&s0` (1.4b's stale-value quirk in the stream argument's slot) aliases the low half of a
    pointer on x64 (works, not faithful to anything there).
14. Kernel Load.cpp, cEngAnswer::Answer's texture-layer chunk (C4701, found in C8): with a layer index >=
    NumTMU - 1 it writes `pendingTex != 0` through an unset pointer; 1.4b writes to the address equal to the layer
    number (0x1000847a: esi = sub, then mov [esi], edx), a near-null write. It needs a device with very few
    texture units (any current GPU reports 8). **Noted only** (the user, 2026-12-14).

15. ~~C7 step 6 (b4771e6c) let Kernel.h's client views of sTexture::SetData (no dataFormat), ~sAutoPointer (no
    bindings = 0: a double delete) and sAutoList::Link (no null list) inline instead of calling Kernel.dll~~ fixed
    (7d31bba3): declarations again, called as 1.4b calls them; every Kernel import 1.4b has that ours lack is now a
    body identical in both views.

---

## 6b. To revisit later (noted 2026-12-14, no plan change)

The rounding devices C7 kept, by what would let them go:

* **When the VC7.1 build is dropped:** the two `volatile float`s inside stage-2 fixes (EnvSim/SEnvMgr.cpp's update
  loop, SH3Collisions/RestrictMovement.cpp COL-20). They make the no-progress test fire under x87; under SSE2 the
  float is rounded anyway.
* **Not needed on x64 (3c); still needed on VS2022 x86:** SH3Controllers/BumpMap.cpp's `volatile float cv`,
  SH3Collisions/SH3ColManager.cpp ImpulseBetween's `volatile float j`, `__forceinline` ClampET
  (Mission/MisFight_inlines.h), `noinline` SdAmbient::SetVolume (SH3Sound/SdAmbient.h) and obj_Hydro::Update
  (Sim/Hydro.h). The x86 convention returns floats in st(0) and /fp:precise lets the compiler chain arithmetic on it
  unrounded; x64 returns them in xmm0. If an x86 build stays, they stay (or become an explicit rounding helper), or
  the small x86 difference is accepted (a behaviour change: the user's decision).
* **Permanent (behaviour on any compiler):** Kernel/ActionOrder.cpp's `volatile double`s and Kernel/Object.cpp's
  `#pragma inline_depth` pair (summation order).

C9 rewrites their comments to say this at each site.

## 7. Decisions (2026-12-08, the user, on Claude's recommendations)

1. The `// FUNCTION: <image> 0x...` address lines (11,091): **kept in the source.** They tie each function to its
   address in the original binary, which is how 1.4b behaviour is checked (evidence from the original binaries
   only); an index file would drift as the cleanup renames and moves functions. The matching narration around them
   goes (C9).
2. The stray untracked files (section 2.4, all in the main checkout `E:\SH3`, none tracked or referenced; four are
   empty, `re_tmp_gd7.txt` is an old match-tool diff, `re\SubTorpedoSys.cpp` an older draft of
   `SH3Sim/SubTorpedoSys.cpp`): **deleted** (2026-12-08), together with the first plan's VC7.1 baseline
   `E:\SH3\build\cleanup_base\` (commit d080e27).
3. The behaviour changes of section 6: decided item by item there.
4. (2026-12-17) C11 and C12: every remaining fixed offset goes, NaN-only differences are accepted, the
   placeholder names are renamed from evidence (section 8).

## 8. C11: the remaining fixed offsets (decided 2026-12-17)

The user's decisions (2026-12-17, on Claude's assessment):

1. **Every fixed offset goes**, the kinds C3 / C4 / C5 left with reasons: the property-table offsets still written
   as literals (331 at the start: EnvSim 106, SH3Sim 76, SH3Controllers 64, Sound 35, camera 25, SH3Collisions 17,
   SH3Sound 6, StateMachineCtl 2), Kernel's own-class offset macros (37), the foreign-object macros (7:
   Modernization 6, CommunityPatches 1), the raw `(char *)p + 0x..` reads (5), the remaining view structs (6: Menu 4,
   Kernel 1, SH3Controllers 1) (counts: `src/tests/cleanup/inventory.py --by-module`). They are also what 3c needs
   gone or checked (section 6 item 13): an offset literal is wrong on x64 wherever a pointer precedes it.
2. **A NaN-only difference is accepted** (reverses the C4 decision for unit_Submarine::vf42 and
   sCamera::SetParameters): a commutative float operation whose operands change order gives the same bits except
   which NaN comes out when both operands are NaN. Such a V1 difference is listed in the commit, with the proof that
   it is the operand order of one commutative operation and nothing else.
3. **Pointers kept in ints** are fixed where they are the same field as an offset being removed (the field gets
   its real type); the others wait for the x64 build (3c), whose compile finds them.
4. The 1,774 placeholder member names (`m_xNN`, `m_NNN`, `_unk`) are renamed after C11 (C12), each name from
   evidence in the original binaries (who reads / writes the field, property, ini or string names, game data);
   a field nothing reads gets an honest name (`m_unused_1C` / `_pad_1C`) with a comment. StateDump's keys follow
   the names, with a rename map for v3_compare.

Proof as in C1-C10 (section 1, src/tests/cleanup/README.md): V1 per commit (code identical, or codegen-only /
NaN-only differences listed), compare_image on the 28 images, the VC7.1 compile of every changed TU and of the
headers' includers, run_all on both toolchains per merge; one V3 with the user at the end.

**State (2026-12-17):** done in three branches (tests7/offsets_kernel, _sim, _ctl; merges 55536a8d, e5e4e5cf,
616d50af) and three follow-ups (68df5db8 the player hull by CShipDamageState::m_pColObject, 688aacef the time
compression manager in Utils/TimeComprManager.h, 08cd53d5 the inventory excludes the five real view classes).
Every C11 inventory row is 0. Accepted V1 differences (each listed in its commit): NaN-only, wpn_Cannon::Update and
amun_Torpedo::Update (the old vf42 site in unit_Submarine came out identical); codegen-only, line immediates,
branch displacements, COM call forms in Kernel, register order in three sh3.exe pages, the time compression
manager's downcast null check. run_all both toolchains 80/80; compare_image 28/28. Open: the V3 with the user.
Left, not offsets: pointers kept in ints outside the changed fields (listed in the branch reports; 3c), the
float-in-int fields of wpn_Cannon (AIG_F / CAN_F), EnvSim's ENV_OBJROOT (a pointer-type view of
sObject::currentSector), and the int view m_nAmmoStore that sh3.exe reads (must move to m_AmmoStore for x64).

**C12 phase 2 (2026-12-17, tests7/statedump_members):**
- StateDump.cpp reads the game objects through their classes: the SdVec view, At<T>() and its k-offset constants are
  gone, and ../MessageNet/ is on Stability's include path.
- The six keys named after offsets or placeholders follow the members: env.sim.precipitation / fadeTime,
  boat.sub.engineMode[0..1] / airPressure, unit.*.hull.damageType.
- re/tools/statedump_rules.py RENAMES maps the old keys for statedump_compare.py and v3_compare.py
  (WP8_STATEDUMP.md "Renamed keys").
- src/tests/cleanup/statedump_emu.py proves the dump identical: 2101 records from the same fields, in the same
  order.
- CameraCmd walks sObject::parent from CAMMSG_GET_ACTIVE.
- A sweep beyond the inventory named:
  - CMsgStream's length / nest;
  - wpn_Cannon / wpn_Searchlight's SSimArmament pointer;
  - CSonarStation::m_pReportContact in MisContacts;
  - m_Frame.t[1], SIDNet's fields and CGuiDials::m_values[0].

The commits list what the sweep left. V1: StateDump's functions only; compare_image 28/28.
