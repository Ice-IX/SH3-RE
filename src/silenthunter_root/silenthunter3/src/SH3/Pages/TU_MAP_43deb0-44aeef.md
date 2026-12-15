# TU map, worker N (0x43deb0-0x44aeef: the three non-page TUs of worker C's range)

| TU file | code | .rdata/.data/.bss | anchor | evidence | status |
|---|---|---|---|---|---|
| CareerUtils.cpp (+ CareerUtils.h) | 0x43deb0-0x4445cf | .rdata 0x5207cc-0x52097f ("German", "English", "%s\\data\\cfg\\Careers...", CrtYear.., "No more flotillas available"); doubles 60.0/24.0/5.0 | 0x43deb0 (IsPlayerHullAboveWater) | strings used only by this range; IsPlayerHullAboveWater..StartNewPatrol (StartNewPatrol knows CountCrewQualifications: same object; pb25 split) | 32/34 (workers Z, AN, AS, BF, BG; pb21-pb25); all functions written |
| CampaignUtils.cpp (name FITTED; CareerUtils.h) | 0x4445d0-0x44647f | .rdata 0x520980-0x520a23 (LoadPlayerSubmarine's "PatrolArea".."SubmarineType") | 0x4448b0 (ArrangeCrewForSide) | **split from CareerUtils (pb25)**: ArrangeCrewForSide reloads both range bounds after `call 0x4408a0` (FindFreeCrewSlot unknown to its object; byte-identical only with that callee outside the TU); LoadPlayerSubmarine/SetCampaignDate know FindCrewSlotForQual (an inline copy, folded to 0x43df60); boundary between 0x4434a0 and 0x4448b0, start at ResetCampaignState by caller grouping (see TU_MAP_41fe00-43d800.md "pb25 pass") | 8/8 |
| MenuUtils.cpp (+ MenuUtils.h) | 0x446480-0x448d4f | .rdata 0x520a24-0x520aef; .bss 0x5471b8 (keys), 0x547268 (position text) kept extern | 0x446480 (LoadMenuKeySettings) | "Settings"/"HighlightChar"..., roman numerals, "%.*f%s", "NO GRID" | 32/33 (worker AG; +1 STUB DrawDial 0x4473e0) |
| MenuMovie.cpp (MenuMovie.h) | 0x448d50-0x44aeef | .rdata 0x520af0-0x520f23: 0.25f, s_MenuTypeNames[20][16] at 0x520af8 (TU-static copy), vtables Movie 0x520c60, TextImg 0x520cf8, AnimScroll 0x520d90, MenuStaticBmp copy 0x520e28, ProgressBar 0x520eb8 | 0x448d50 (ResetMenuCursor) | GetClassID 0x40e/0x40f/0x412/0x413 | 51/53 (+2 STUB; MakeQuad matched by BF) |

## Functions
* CareerUtils: IsPlayerHullAboveWater 43deb0 (returns int 0/1), MapRankIndex 43def0, FindCrewSlotForQual 43df60,
  CheckEquipmentCrewSlot 43e050, MakeCareerDir 43e4d0, StoreTubeConfig 43e580, PatrolsFileExists 43e9e0,
  IsSpecialSlotKind 43ffa0, FindFreeCrewSlot 4408a0, GetYearPeriod 440b20/440ba0, SplitDate 440c10,
  CEarthCoords::DistanceTo 440c70 (sh3's own copy), SetTextLanguage 440cb0, UpdatePortDate 440d00,
  CheckCampaignDate 444720, CheckCareerStart 4447f0, FindNearbyBase 444ca0, AdvanceCareerDays 445a60.
  STUB (body written, see reasons in the source): MarkPromotions 43ea60, InitQualificationFlags 43ebb0,
  InitCrewRanges 440020, CountCrewGrades 440180, CountRatingGrades 440290, CountNewSkill 440390,
  PrepareCareerStart 440900, UpdateCareerStatus 4412d0,
  UpdateCareerAfterDays 442760, UpdateAvailableFlotillas 442980, UpdateFlotillaBase() 443060,
  UpdateFlotillaBase(career, patrol) 443250, ResetCampaignState 4445d0, ArrangeCrewForSide 4448b0.
  Not written: ReloadCareerState 43eca0 (0x1300 bytes), 440430 (crew medal/qualification count, 10 params),
  SaveCareer 4416c0, UpdateCareerDate 442a80, 4434a0, LoadPlayerSubmarine 444e80, SetCampaignDate 445b60.
* MenuUtils: LoadMenuKeySettings, FindMenuKey, IsMenuKey, FindItemByKeyName, DrawLine, DrawCrossMark, DrawCross,
  DrawFlag, DrawDiamond, DrawCircle, GetTorpedoName (roman numerals), ParseIntList, SplitDegrees, DrawLabel,
  DrawValue, DrawClock, GetCompassName, FormatPosition, FormatDate, FormatDateTime.
* MenuMovie: all four controls (ctors, copy ctors, ??_G, IsKindOf/GetClassID/CloneItem, Action/Draw), Movie::Load,
  ProgressBar dtor/SetText (MenuText slot 3 override), TextImg CountPages/Layout/DrawPage, AnimScroll Restart,
  log helpers BuildLogText 449720, LayoutLogText 4497b0, CountLogPages 449850, DrawLogText 4498c0, InitLogText 449a20,
  VecSub/VecAdd/VecScale 449be0/449c10/449c40 (used by Mission), MenuStaticBmp inline copies 449c70-449cf0.
  STUB: MakeQuad 449330 (store scheduling), ProgressBar::Draw 44a2b0 (not written), AnimScroll::Draw 44aba0 (regalloc).

## Idioms
* `char buf[N] = "\0";` gives the word store + rep stosd/stosw zero fill (vs `""`: byte + stosb).
* `used = 0; count++;` (not `count++; used = 0;`) gives the load/inc/store of a member counter.
* `while (msg && page > 0)` after an explicit `if (!msg) return;` reproduces the unrotated skip loop.
* A 3x3 `for i for j` copy keeps the outer 3-iteration loop (cl unrolls only the inner one) -- the
  progress bar copy ctor copies m_rgb[0..2] (the third row overlaps m_value..m_charText).
* The font is passed `(unsigned short)m_format` through a font view whose flags parameter is
  `unsigned short` (gives `xor ecx,ecx; mov cx,[..]`, not movzx).
* `x ? f(a) : f(b)` with identical calls gives the push/jmp/push + one call shape.
* Load (MovieTex): `char* p = EngAlloc(..); obj->m = p;` keeps the member pointer re-read after the call.
* 0x53cfa8 is an object pointer (thiscall GetName(double,double) 0x49f980), not an int.

* (worker Z) Locals initialised *before* the last read of a parameter keep cl from packing them into the
  dead parameter slot (CheckEquipmentCrewSlot: `int comp = -1; int slot = -1;` before `gi->m_guns[k--]`).
  The same packing happens when a parameter is copied to a local pointer (FindNearbyBase: use the parameter
  through a cast macro instead of `CObjectivesZ* objs = (CObjectivesZ*)objectives;`).
* (worker Z) Separate loop variables per loop (`for (int a..)`, `for (int b..)`) instead of one reused `i`
  changed an address operand order (StoreTubeConfig).
* (worker Z) Copying two globals to locals before a search loop (`int ver = g_subVersion; int mode =
  g_CampaignMode;`) fixed their register assignment and a pooled-string reloc (UpdateCareerRank).
* (worker Z) `!(UnitDistance(u, p) > range)` gives `fld range; fcompp; test ah,5; jnp` (FindNearbyBase).
* (worker Z) Format string fetched into a local before sprintf (`char* fmt = GetString(0x2d);`) reproduces
  the original call order (GetString(fmt) before GetString(arg)).
* (worker Z) Open problem in this TU: loops over g_CrewRanges whose body stores into g_crew[j] reload
  `g_CrewRanges[k].last` (and other globals) every iteration in the original; cl hoists them and counts
  down (MarkPromotions, InitQualificationFlags, CountRatingGrades).  Not fixed by array/struct/volatile/
  pointer declaration variants or a function taking their address.
* (worker Z) CareerUtils.cpp has local views (CGameInfoZ, SCareerZ, SFlotillaZ, SPatrolZ, CCrewRecU) with
  gameinfo.h offsets for the CGameInfo fields GameShared.h lacks.

## Requests
* (worker Z) GameShared.h CGameInfo lacks (CareerUtils.cpp uses local views): m_comps[4][15] SCompartmentCfg
  (+0x1cca84), m_tubeCounts[7] + per-slot lists (+0x1d9d6c..+0x1d9e3b), m_guns as int[10] at +0x1d9e68
  (union exists), m_compCrew[11][15] (+0x1da0c8); SCareer +0x16c CrtPort, +0x170/+0x178 doubles,
  +0x180 heading, +0x184 port name, +0x448 tube counts/lists; SFlotilla m_date0/m_month0 (+0x154c/+0x1574),
  departure points (+0x15f0/+0x1640/+0x1690).  CareerUtils' `g_CampaignDates` is now
  `SSubmarineCfg g_submarineCfg[4]` (gameinfo_decls.h name, crew min/max fields).
* (worker Z) The crew quota table really starts at 0x5fd6b0 ([side*12 + k][0..1]); g_CrewQuota (0x5fd6b4) is its
  `[..][1]` member.  ArrangeCrewForSide reads `[..][0]`.
* (worker Z) New in CareerUtils.h: FindCrewSlotForQual, CheckEquipmentCrewSlot, StoreTubeConfig, MarkPromotions,
  InitQualificationFlags, UpdatePortDate, UpdateCareerAfterDays, UpdateAvailableFlotillas, both
  UpdateFlotillaBase overloads, ArrangeCrewForSide, FindNearbyBase, AdvanceCareerDays (same signatures as the
  callers' ext headers / gameinfo_decls.h; gameinfo_decls.h's `AdvanceDays` at 0x445a60 is AdvanceCareerDays).
* Other TUs' invented declarations can now use CareerUtils.h / MenuUtils.h / MenuMovie.h:
  PagesF_ext.h DrawCross/DrawMarker/DrawDial (cam is sCamera*), PageLogText/CountLogPages/DrawLogText
  (real signatures in MenuMovie.h), PagesG_ext.h GetTorpedoName/ParseIntList (MenuUtils.h),
  PageBarracks.cpp Func43deb0 / Game.cpp IsPlayerHullAboveWater (returns int), PagesE_ext.h CMenuAnimScrollE
  (use CMenuAnimScroll; m_1080 is float m_time).
* CMenuProgressBar ctor parameters are now (r0,g0,b0, r1,g1,b1, value, bool horizontal, bool dir, text,
  tr,tg,tb, int border); Game.cpp's call still compiles to the same pushes (Game.cpp 322/328 unchanged).
* menucontrols.h declares `extern const char g_MenuTypeNames[][16]` but every TU has its own copy
  (0x51dca8 Game.cpp, 0x520af8 here, 0x52cb58 menucontrols): it should be a header `static const` table.

## Worker AG (MenuUtils completed)
* Written (all MATCH): CThickLine (thick 2D line as a 4-point quad strip; MenuUtils.h) ctor 0x446610, Init 0x4479d0,
  Segment 0x447a90, Continue 0x447c20, DrawSegment 0x447d80, DrawCircle 0x447dc0, DrawArc(radii) 0x447ef0,
  DrawArc 0x448200; DrawMarker 0x446c50 (triangle, filled via BeginDrawPrimitive with the TU's sMaterial
  0x5471c0, kept extern: dynamic init 0x51b270, atexit 0x51c890), DrawRotatedSprite 0x447100, DrawArcLine 0x4484e0,
  DrawArrow 0x448680.
* STUB DrawDial 0x4473e0 (49 byte diffs, spill-slot order of u/v/du/dv/r/g/b only; original order v,r,g,b,x,y,du,u,dv,hdu;
  not affected by declaration order or names).
* .bss: 0x5471b8 keys, 0x5471c0 sMaterial (0xa8), 0x547268 position text after the dynamic object = probably a
  function-local static of FormatPosition (codegen-recipes item 9).  All still extern.
* Idioms: an sPoint array filled with an aggregate initializer `{ x, y, 0, r, g, b, a, 0, 0 }` (explicit u/v zeros: the
  explicit fields get `mov [],0`, the implicit ones a zero register) reproduces the store pattern and keeps cl from
  forwarding the stores (later `pts[1].x += ...` reloads from memory).  The ctor's 4-point default copy is a local
  aggregate + memcpy; `for (i < 4) m_list[i] = &m_pts[i];` (unrolled) fixes the store order.  The quad offsets as
  `float o[2]` (array) give the original 12-byte frame (3 slots with one unused); scalars give 8.  Sin/cos arguments
  computed into locals before the call (`float py = fastsin(a)*r + y; float px = ...; Continue(px, py, -1)`), loop
  locals declared inside the loop, and the final `Continue(x1, y1)` duplicated into both arc branches (cl merges
  the call tails itself).  `(2.0f - rcp * len) * m_width * rcp` with FastSqrt/FastRcp as by-value inline helpers.
* DrawMarker/DrawDial are declared in PagesF_ext.h with older signatures (void* cam, int flags); MenuUtils.h has the
  real ones (DrawDial's last parameter is a float vertex alpha).

## Worker AN (CareerUtils)
* New (all STUB, body complete): CountCrewQualifications 0x440430 (10 count pointers; officers loop has two source copies
  of the body, `if (mode != 0 && mode != 3) {..} else if (k != 10) {..}`; regalloc: original keeps q8/off in edx/ecx),
  UpdateCareerDate 0x442a80 (flotilla re-selection + "No more flotillas available"; regalloc), LoadPlayerSubmarine
  0x444e80 (99%, 23 bytes: g_pGame in ebx vs edi in the departure-base search), SetCampaignDate 0x445b60 (86% aligned).
* ResetCampaignState 9 -> 4 bytes (`m_310 = m_310 * (F * F * F)`; remaining fmul/fmulp order resists every spelling).
* Not written: ReloadCareerState 0x43eca0, SaveCareer 0x4416c0, 0x4434a0 (each 0x10a0-0x1300 bytes).
* Not ordinal-sensitive (new tool re/archive/tools/sh3_ordsweep.py, 64-residue typedef sweep on line 1): UpdateCareerRank,
  ResetCampaignState, GetFileDate, CountCrewQualifications, LoadPlayerSubmarine.
* Idioms: `int ver = g_subVersion; int mode = g_CampaignMode;` before the 12-entry g_TorpRoomCfg search fixes its
  edx/edi (also in LoadPlayerSubmarine); `int slot = -1; int comp = -1;` (reverse order) for the FindCrewSlotForQual
  out-parameters; if/else branch order follows the original block layout (`m_base != -1` first, `UPGZ(7) > 0` first).
* Local views (requests for GameShared.h CGameInfo): +0x236328 boat class name, +0x1d9e90 int[12] upgrade levels
  (engine, hull, [2..7] special, [10] ALB, [11] TAR), +0x1d9ec8 E01 string, special-equipment tables indexed by string
  id (+0x14ff08, +0x152f08, +0x156160, +0x158cb0, +0x15ba58, +0x1669f0, +0x169c48 names; +0x1fd298/+0x203fe0 campaign
  lists).  g_TorpRoomCfg view gained m_year[10] (+0x84), m_guns[10][7] (+0x7b4), m_upgrades[10][10] (+0x8cc)
  (= gameinfo_decls.h SSubAmmoCfg).
* LoadPlayerSubmarine's parameter is a bool in the original (byte test; `(char)a` here); the callers' headers
  (PageCareerMenu.h, PagesK_ext.h) declare `int`.

## Worker AS (CareerUtils)
* ReloadCareerState 0x43eca0 MATCH (rebuilds the career record of the patrol from all patrol records; local views
  SCareerV / SPatrolV for the statistics fields GameShared.h lacks; PlayerAwardMedals 0x4e86a0 called through
  `CGameInfoMedalView`).
* SaveCareer 0x4416c0 STUB (99.3% aligned, 6 instructions: in the two strcpy into the patrol record the original loads the
  patrol pointer before the source lea; not ordinal-sensitive, `&x[0]` and view-cast destinations tried).
* StartNewPatrol 0x4434a0 (new name; ends the patrol: grows m_patrols/m_careers by 25 when full, end date, crew counts,
  medal / promotion clamps, saves Patrols.cfg, ReloadCareerState) STUB, 40 bytes: eax/edx/ecx naming of the g_pGame chain
  in the alloc/copy loops; not ordinal-sensitive.
* Retried without success: ResetCampaignState (pow / reference / reassociated spellings), UpdateCareerRank (heading local).
* Idioms: unrolled constant `for` loops give the `patrol*0x174` / `*0x1b76` scaled-int addressing (upgrades split into
  loops of <= 8: a 12-loop is only unrolled by 6); a block-scoped `{ int a = 0, b = 0, c = 0; ... }` for the first
  out-parameter call reproduces the original's stack-slot sharing with the later q0..q2 (frame order is not affected
  by declaration order or names); `x > (int)(...)` (not `(int)(...) < x`) for `cmp [mem], eax; jle`; a bool field
  assigned from a bool function with `test al,al; setne` needs `(char)f() != 0`.
* Requests (GameShared.h): CGameInfo::PlayerAwardMedals() 0x4e86a0, SaveCareerSection(int, int, CIniFile*) 0x4e4940,
  ResetCareerRecord(int, int) 0x4eece0 (view classes CGameInfoMedalView / CGameInfoSaveView / CGameInfoResetView until
  then); CGameInfo floats m_renownStepCrew..m_sunkInPatrolKnights (+0x1d9918..), m_renownStep[4] (+0x1d9b08), m_hull
  (+0x1feabc), m_medalsInPatrol[7] (+0x1feadc); SCareer statistics (+0x8..+0x58, +0x1b8..+0x1cc, +0x3cc guns/upgrades)
  and SPatrol +0x7c..+0xbc, +0x5f00..+0x5f40, +0x6dd4.  Globals used by name: g_careers0Ini_0j, g_patrolsIni,
  g_lastHull, g_PlayerMedals (0x5f6014; gameinfo_decls.h calls it g_career5f6014: alias to unify).

## Worker AU (CareerUtils): 20/42 (unchanged)
* ResetCampaignState 0x4445d0: the original cube is `fld f; fld st(0); fmul [f]; fmulp st(1)` (f * (f * mem)). Every float spelling
  (parenthesisations, `*=`, m_310 first/last, pointer/reference/local copies) gives the same 4-byte diff; a `(double)` cast on one
  factor gets to 2 bytes (`fld [eax]; fmul st(1)` instead of `fld st(0)`), not kept.
* UpdateCareerRank 0x440f10 (5 bytes, heading pushed via ecx instead of eax, then g_pGame in edx instead of ecx): a float local,
  an int local for m_1d9e48, a career pointer local and `unit != NULL` change nothing.
* sh3_ordsweep 0..63 on 0x440f10 / 0x4445d0 / 0x444e80 / 0x4434a0: identical byte counts for every residue (not ordinal ties).


## Worker BE (CareerUtils): 20/42 (unchanged)
* Ordinal sweep 0..63 (sh3_ordsweep.py) over 0x440f10, 0x4445d0, 0x4434a0, 0x444e80, 0x440180 and 0x440020: flat.
* 0x4445d0 ResetCampaignState (4 bytes, `fld st0; fmul [eax]; fmulp` against our `fmulp; fmul [eax]`):
  a reference or pointer local, `f * (f * f)`, `(f * f) * f`, the outer product swapped, `*=`, and an inline
  Cube(const float&) / Cube(float) all give the same 4 bytes or worse.
* 0x440f10 UpdateCareerRank (5 bytes, heading through ecx instead of eax): a float local, a 0 argument instead of
  NULL, a (float) cast, and a cached CCareer* gave no change.

## Worker BF (CareerUtils 20/42 -> 21/42; MenuMovie 50/53 -> 51/53)
* New MATCH 0x4445d0 ResetCampaignState. The cube is
  `float* f = &factor[level]; float k = *f; m_310 = m_310 * (k * (k * *f));`. The value is copied to a local
  and one factor is re-read through the pointer, which gives the original `fld [f]; fld st0; fmul [eax]; fmulp`.
  `k * *f * k` also matches. `*f * *f * *f`, a const reference, pow(f, 3) and `(double)` + pow do not.
  FITTED: the original spelling is unknown. The statement is kept on one line.
* New MATCH 0x449330 MakeQuad (MenuMovie). It needed two fixes:
  * The signature is `void MakeQuad(SQuad& out, ...)` with `out = q;` at the end. The original does not return
    the hidden pointer in eax: it loads edi from the first argument for the rep movsd.
  * `memset(q.p[k]._b, 0, 16)` per vertex, for the four int dwords only. s/t stay float `= 0` (immediates in
    the original). memset over s..._b[3] (24 bytes, as in NavMap) is worse. No callers yet.
* UpdateCareerRank 0x440f10 / LoadPlayerSubmarine 0x444e80: both differ in the same block, the departure-point
  write (heading pushed via eax, and a register rotation of the following g_pGame chain). Tried without effect:
  * an assignment-in-condition unit test, a `void*` unit, a nested scope, a pointer to m_base, an empty else;
  * an inline WriteDeparturePoint(double, double, float) helper, by value or by reference. It spills its
    parameters: frame +8, 320 bytes.
* StartNewPatrol 0x4434a0 (40 bytes): the original reuses eax for `(n + 25) * size`, ours a fresh register. Not
  retried beyond reading it.

## Worker BG (CareerUtils 21/42 -> 26/42)
* New MATCH 0x4434a0 StartNewPatrol, 0x444e80 LoadPlayerSubmarine, 0x440f10 UpdateCareerRank, 0x4415e0 GetFileWriteTime,
  0x4416c0 SaveCareer. All five were register-naming near misses fixed by one idiom (see Idioms below).
  * StartNewPatrol: `{ int n = GIC()->m_nPatrols + 25; tmp[a] = EngAlloc(n * sizeof(SPatrol), 0, 0); }` in all four alloc loops
    (only the two tmp loops: 22 bytes; only the first: 31). FITTED, noted in the comment above the annotation.
  * LoadPlayerSubmarine / UpdateCareerRank: `int id = GIC()->m_flotillas[flot].m_bases[b];` before
    `FindUnitByName(g_MenuStrings.GetString(id), NULL)`. This fixed the departure-base loop registers (ebx/edi), the
    heading push (eax) and every later g_pGame chain rotation. A `char* name = GetString(..)` local instead gives 16 / 9 bytes.
  * GetFileWriteTime: `int m = local.wMonth + 0x2b2; char* month = g_MenuStrings.GetString(m);`.
  * SaveCareer: `int loc = PATS(patrol).m_startLocation; strcpy(RECS.m_portName, g_MenuStrings.GetString(loc));` (the
    "strcpy load order" of the old note was a consequence of this register choice).
* Renamed GetFileDate -> GetFileWriteTime (ALIAS at 0x4415e0 with gameinfo.cpp): parameters `long*` as in
  game/gameinfo_decls.h; PageLoadCareer.cpp's declaration, calls and date/time locals follow (int -> long, same code).
  The return type stays `bool` (the original returns `xor al,al` / `mov al,1`; `int` costs the MATCH: 160 bytes).
  Request: gameinfo_decls.h should declare `bool GetFileWriteTime(HANDLE, char*, long*, long*)`.
* Not TMP-length sensitive: UpdateCareerRank, LoadPlayerSubmarine, StartNewPatrol, SaveCareer gave identical results at
  cl TMP lengths 30, 34 and 55 (probe with SH3MATCH_REPORT_DIR, cltmp.make length patched).
* Tried without result:
  * UpdateCareerRank before the fix: an inline `GICf()` accessor (whole function: 286 bytes; second half only: no change),
    `CUnit*` unit with casts, a `(char*)unit + 0x78` heading, `unit` declared before the CMission.
  * LoadPlayerSubmarine base loop before the fix: swapped compare, an `n` bound local (25), `+ 750` on the left (321).
  * CountCrewGrades 0x440180 (the original keeps 6 in edx and bases the second loop's pointer on +0x58 kind): `> 5`,
    `6 <= grade`, a kind local. No change or worse.
* Remaining near misses by alignment (sh3_regdiff): CountCrewGrades 93.8%, UpdateCareerStatus 92.9% (doubles stored
  as cur*0xba*8, cur kept in ebp), CountCrewQualifications 90.3%, SetCampaignDate 86.1%, UpdateCareerDate 84.0%.

## Idiom (worker BG): an int local for a call argument
When the original puts a computed call argument (`x + const`, an array element) in a different register than ours,
and the whole later g_pGame chain rotates registers, compute the argument into an `int` local first, on the same line
(`int id = expr; f(g(id));`). A `char*` local for the result of the inner call does not do the same. It worked 5 out of 5
times in this TU. It did not help PageBarracks ShowCategoryInfo (GetString(0x1c3 + ..), worse).

## Worker BJ (CareerUtils 26/42 -> 27/42)
* New MATCH 0x445b60 SetCampaignDate (was 86% aligned, 1104 bytes). Four fixes, in order of effect:
  * The upgrade levels are read in **index form at every use**: `#define upg (g_subAmmoCfg[idx].m_upgrades[yi])`
    in place of `int* upg = ...` (1104 -> 697). The original folds the symbol into each access
    (`lea esi,[ebp+ecx*8]` then `[esi+0x56733c]`); a named pointer gives `add esi,sym` (codegen-recipes item 13).
  * **Branch order**: `if (u < 0) { -1 stores } else { q, u }` in SETUPGZ (697 -> 572) and in the explicit upg[4]
    block (572 -> 4). The upg[2] block keeps `>= 0` first.
  * `int ver = g_subVersion; int mode = g_CampaignMode;` before the g_subAmmoCfg search (edx/ecx loads; the
    LoadPlayerSubmarine idiom; the reverse order does nothing).
  * `int slot = -1; int comp = -1;` (slot first: store order of the two out-parameters).
  FITTED: the macro and the branch orders are the spellings that reproduce the code, not recovered source.
* Tried without result:
  * CountCrewGrades 0x440180 (6 in edx, induction base on kind): a `minGrade`/`six` local, a kind local,
    `continue` forms, a new loop variable, nested `if`, an if-chain instead of the switch (77), `default:`.
  * CountRatingGrades 0x440290: zero-store order (112), nested quota test, `default:`.
  * CountNewSkill 0x440390: flat `((int*)..)[slot * 0x39 + idx]` indexing gives the same code (cl already forms
    slot*0x39); the difference is that the original keeps slot*0x39 in ebp for the j loop instead of a pointer IV.
  * UpdateCareerStatus 0x4412d0: swapped cur/career declarations (583), `cur + 0`, a copied index, a
    `double*` byte-offset form: no change to the cur*0xba*8 double stores.
  * UpdateCareerDate 0x442a80: the int-local idiom for `GetString(flot + 0x386)`: no change.
  * UpdateAvailableFlotillas 0x442980: an `nf` bound local (218 -> 203, not kept), a split `n++`.

## Worker W20 (CareerUtils 27/42 -> 29/42; item 20 / item 21 pass)
* New MATCH 0x440180 CountCrewGrades. The second loop's strength-reduced crew pointer is based on the field with the
  most IL references: ours had one reference each to id/grade/kind and cl based the pointer on grade (+0x48); a dummy
  extra read of `kind` moved the base to kind (+0x58) and also gave the original's `mov edx, 6`. The equivalent source
  with one more `kind` reference is the officer body written twice, as in CountCrewQualifications:
  `if (g_CampaignMode != 0 && g_CampaignMode != 3) { switch (kind) .. } else if (k != 10) { switch (kind) .. }`
  (cl merges the two switches, so the code is the same; the extra reference only exists in the IL). The
  `else { if (k != 10) .. }` nesting with the branches swapped gives the same result. FITTED (spelling).
* New MATCH 0x440020 InitCrewRanges. `int mode = g_CampaignMode;` read once for the `mode == 0 || mode == 3` test and
  used for the [9]..[11] quota rows (on the same line as the `if`, so no line moves). The original reloads the campaign
  index after the [8] row and re-derives `mode * 0x60` from it; with `g_CampaignMode` everywhere cl kept the first
  `mode * 0x60` CSE in eax for the whole function. Same idea as item 21 (an int local), applied to a global. The
  same change in PrepareCareerStart 0x440900 (which repeats the block) makes it worse (37% -> 29-32%), as does moving the
  counter zero stores below the ranges.
* Item 20 calibration results (dummy store to an extern global; none kept):
  * UpdateCareerStatus 0x4412d0: not a rank question. The original keeps `cur` alive in ebp and indexes the two double
    stores as `cur * 0xba` scaled by 8 (a separate value), while ours folds every use into the `cur * 0x5d0` CSE.
    `((double*)rec)[cur * 0xba + 0x2e]` gives exactly the same code as the field form; an `int d = cur * 0xba` local is worse.
  * CountCrewQualifications 0x440430: no call-crossing values involved; the differences are region allocations (q8/off
    pointers in edx/ecx, the k / range-pointer stack slots swapped, loop entry). Not attempted further.
  * UpdateAvailableFlotillas 0x442980 and UpdateFlotillaBase 0x443060: loops without calls on the hot path. +1 on
    g_pGame, `date` or `i` and a recomputed date (no local) change other registers and never give the original's
    g_pGame-in-edi / i-in-ebp. Not count-decidable.
  * InitQualificationFlags 0x43ebb0: one more reference to the constant 3 does make 3 a register candidate (esi), but
    only in the first loop (region allocation); the original keeps 3 in edi in both loops and reloads
    `g_CrewRanges[k].last` in the inner loop, together with a `lea edx, [ecx + m_da]` memset destination.
    `&m_da[0]`, a `bool*` local, `(char*)&rec + 0xda` and `true, 9 * sizeof(bool)` give identical code.

## Logic audit (worker LA, CareerUtils 29/42 -> 29/42)

Method: `E:\SH3\build\w_audit\audit.py` (scratch, removed) compared per STUB the call targets and their order, immediates, field displacements, globals/literals (by content) and branch kinds of our object against the original; "fingerprint identical" means no difference in any of them. Differences were then read side by side in the disassembly. "unverified" = the fingerprint differs and was not read by hand in this pass.

* ArrangeCrewForSide 0x4448b0: the swap loop calls the new inline `MapRankIndexI(i)` (the MapRankIndex body), which re-initialises the table every iteration as in the original instead of letting cl unroll (979 -> 599 bytes). Left: the original indexes the quota table as `[side*12 + k]` 8-byte pairs; a `(int(*)[2])` cast form gave no change.
* CountNewSkill 0x440390: `(&g_crew[0].list[4])[slot * 0x39 + idx]` spellings compile identically (110).

STUBs: 12 logic-verified (FIXED = verified after a fix this pass), 1 unverified.

| STUB | function | logic | checked | remaining difference |
|---|---|---|---|---|
| 0x43ea60 | MarkPromotions | verified | manual: all compares, thresholds, counters and slot exclusions vs disasm | loop shape / hoisting |
| 0x43ebb0 | InitQualificationFlags | verified | manual: bounds, memset, list/flag stores | register (3 in edi), loop shape |
| 0x440900 | PrepareCareerStart | verified | manual: quota rows, both loops, counters, i != 10 | strength reduction / register |
| 0x4412d0 | UpdateCareerStatus | verified | fingerprint: only the `cur * 0xba` multiplier is formed differently (known CSE case) | CSE scope |
| 0x442760 | UpdateCareerAfterDays | verified | manual: `exit` import is the same (naming), [n-1] index folded differently | register / CSE |
| 0x442980 | UpdateAvailableFlotillas | verified | fingerprint: calls, immediates, branch kinds identical; field/global set differs only by address folding | CSE / addressing form |
| 0x442a80 | UpdateCareerDate | verified | LA2 manual: +1/+31 bounds, -1939 year index, m_flotList[0..7] = -1, m_flotSel = -1 after UpdateCareerAfterDays, the m_flotList search and the "No more flotillas" exit, GetString 0x39/0x2d and the radio/ShowOK calls with their arguments, date0/month0/endYear/endMonth/base fields and the `- 750` store; MessageBoxA naming only. 0x8de47 = 0x23791c / 4 is the original's strength-reduced f*0x1e00 index base; frame 0xe0 vs ours 0xe4 | strength reduction / frame |
| 0x443060 | UpdateFlotillaBase | verified | fingerprint: calls, immediates, branch kinds identical; field/global set differs only by address folding | CSE / addressing form |
| 0x443250 | UpdateFlotillaBase | verified | fingerprint: calls, immediates, branch kinds identical; field/global set differs only by address folding | CSE / addressing form |
| 0x4448b0 | ArrangeCrewForSide | verified | manual: quota rows, map table, swap loop, both range loops, FindFreeCrewSlot | record index scaling (FIXED inline map: 979 -> 599) |
| 0x440290 | CountRatingGrades | verified | fingerprint: calls, immediates, branch kinds identical; field/global set differs only by address folding | CSE / addressing form |
| 0x440390 | CountNewSkill | verified | manual: both list tests, arguments, inner loop | strength reduction (dword index form) |
| 0x440430 | CountCrewQualifications | verified | fingerprint: calls, immediates, branch kinds identical; field/global set differs only by address folding | CSE / addressing form |

## Logic audit, second pass (worker LA2, CareerUtils 29/42 -> 29/42)

* UpdateCareerDate 0x442a80 read against the disassembly: no logic error (table). STUBs: 13 verified, 0 unverified.
* CountNewSkill 0x440390: our first test already has the original's `(slot*0x39 + idx)*4` form; the difference is the j loop, where the original recomputes `[(j + slot*0x39)*4]` each iteration (slot*0x39 kept in ebp) and ours strength-reduces it into a pointer. `(int (*)[0x39])` casts and an inline `HasSkill(slot, k)` helper give the same code (110).
* CountRatingGrades 0x440290: ours keeps g_CampaignMode in edi (reloaded after `(*c)++`), the original reloads it at the quota test. A nested if, `*c += 1`, a flat `cat[mode * 12 + k]` index and a record pointer local: no change (113).
* MarkPromotions 0x43ea60: the original reloads g_CampaignMode, the crew counters and `g_CrewRanges[k].last` in every iteration as if the `m_d0 = true` byte store could alias them; ours hoists all of them. A record pointer for the store, for the whole loop body, and a `bool*` for the flag: no change (270).

## Behaviour fixes (logic errors corrected)

Checked by worker BF against the previous source (git snapshot 7224d81) and the audit tables above.

* None in CareerUtils. No audit pass found a wrong constant, condition, field or index here.
* Shape only. These were match-driven rewrites that behave the same as before:
  * InitCrewRanges 0x440020: g_CampaignMode is read once into a local. Nothing between the reads writes it.
  * CountCrewGrades 0x440180: the kind switch is duplicated in both arms.
  * ArrangeCrewForSide 0x4448b0: uses the inline MapRankIndexI, which has the same table.

## Worker NM6 (CareerUtils 29/42 -> 29/42; near misses, no source change)

* UpdateAvailableFlotillas 0x442980 (original: g_pGame in edi, date in edx, the career pointer in eax and not
  reloaded between the two date tests; ours: g_pGame in eax, a `lea esi,[career + f*0x7800]` base, and the career
  reloaded before the second test). These were tried, and each is identical or only renames labels:
  * GIC() as an inline accessor returning `CCareer*`, `CCareer*&`, `CGameSim*` or `CGame*`;
  * `int n` declared before `date`;
  * `m_flotList[n] = ..; n++;`;
  * `last--`, `-1 + m_nPeriods`;
  * three operand orders of the date formula.

  Swapping the compare operands changes only the jcc forms. Not count-decidable (no calls, item 20).
* CountCrewQualifications 0x440430: the original enters the k loop with the `&g_CrewRanges[k].last` pointer in eax
  and reloads it on the back edge; ours reloads it at the loop head. It also names the q8/sea/po argument registers
  edx/eax/ecx where ours uses eax/ecx/edx. These change nothing:
  * a chained `*off = *po = *sea = *q8 = 0`;
  * `int k` declared before the zero stores;
  * `int j` declared outside the inner loop;
  * a `CCrewRange* r` local.
* No behaviour difference found.
## Worker W29B, item-29 re-audit (2026-11-04): CareerUtils 30/42 (unchanged)
* CountCrewGrades 0x440180, FITTED duplicated kind switch: re-checked and kept. The original's second loop reads
  exactly id (`[ecx-0x20]`), grade (`[ecx-0x10]` against edx = 6), g_CampaignMode, the k == 10 test as a pointer
  compare (`cmp ecx, 0x5f6b78`, record 10's kind field) and kind (`[ecx]`); no read of another variable. The
  single-switch real forms `if ((mode != 0 && mode != 3) || k != 10) switch ..` and `if ((mode == 0 || mode == 3) &&
  k == 10) continue; switch ..` both give 80 bytes (pointer based on grade again). The duplicated switch is the only
  form found whose IL has the extra kind reference; kept as FITTED (spelling).

## Worker R13S, recipe-13 sweep (2026-11-10): CareerUtils 30/42 -> 31/42
* Scan: every non-MATCH function of the SH3, SH3\Pages and Menu TUs (PageBarracks excluded), disassembled from the
  vanilla image, for `imul r,K` followed within a few instructions by `lea r2,[r+sym]`. Three hits only:
  InitQualificationFlags 0x43ebb0, ArrangeCrewForSide 0x4448b0 (ours already has the lea for the swap target;
  the residue is the quota indexing and the frame) and MapTools Fill 0x4a9d50 (ours already has the lea).
* **InitQualificationFlags 0x43ebb0: MATCH.** `SCrewRec* crew = g_crew;` (on the `bool any` line, line count
  unchanged) and the alias for the first loop's memset and for the whole second loop; the first loop's tests and
  the list loop stay on the global. Two effects:
  * the writes through the alias are no longer known to miss `g_CrewRanges` (in the original both are members of
    one g_CrewData, see PageBarracks_ext.h), so cl reloads `g_CrewRanges[k].last` in the inner loop as the
    original does; the "cl counts down" difference was this;
  * the first loop's memset gets the original's `lea edx,[ecx+g_crew+0xda]`.
  FITTED: the mix of alias and global forms in the first loop (all-alias: 34 bytes, register choice of -1/3).
* Bulk alias form (`crew` on the body's brace line, every `g_crew[` -> `crew[`) on the other STUBs, none kept:
  MarkPromotions 270 -> 291, PrepareCareerStart 238 -> 240, ArrangeCrewForSide 599 -> 595 (+4 reloc errors),
  CountCrewQualifications 854 -> 881; UpdateCareerStatus, UpdateCareerAfterDays, CountRatingGrades unchanged.
* CountRatingGrades 0x440290: the alias, a `CCrewQuota*` local, a mode local in the second loop, `*b = *b + 1`
  and `*&g_CampaignMode`: all unchanged (113). Ours keeps g_CampaignMode in edi (reloaded after each `inc`);
  the original keeps b and c in ebp/ebx and reads the mode at each use.
* No behaviour difference found.

## fableA9 (2026-11-15): MenuMovie.cpp in sh3.exe's emission order

* MenuMovie.obj now comes out in address order (11 breaks -> 0, 53/53 kept, fullcheck OK, object span 0x448d50-0x44aee8 for the
  member's 0x44aef0): a full-member candidate. The TU has its own PCH (MenuMovie_inl.h = `<math.h>` + `<string>` + PagesC_ext.h +
  FastFtoi, SH3/build.json `tu_options`; FITTED), ResetMenuCursor stands in front of `#include "MenuMovie.h"` (FITTED), and the
  source is in class order with the members that sh3.exe emits in the end phase written through PCH inlines (`new char[n]` /
  `delete[]`, FastFtoi, the base class's IsKindOf) or in front of the functions they call. MenuMovie.h: CloneItem declared first,
  `CMenuProgressBar::Action` and the destructors of CMenuProgressBar / CMenuAnimScroll defined in the .cpp.
  Mechanism and measurements: re/archive/docs/cl-emission-order.md "A mid-TU block of inline virtuals", codegen-recipes item 172.
