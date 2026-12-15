# TU map 0x465b30-0x46bc1f (worker I)

These are the unstarted pages from worker E's range. The shared declarations are in `PagesI_ext.h`.

| TU file | code | .rdata / .bss | anchor | evidence | sh3match |
|---|---|---|---|---|---|
| PageTransfer.cpp/.h | 0x465b30-0x466b6f | .rdata 0x522d68-0x522e1f (vtables 0x522d68/84/90, "TransferMenu" 0x522e10) | ctor 0x465b30 (0x15000000) | The previous TU is PersFiles (??_G 0x465af0). Refresh is ICF-folded into 0x48f060 (CPageCareerHist::Refresh). | 6/9 |
| PageMuseum.cpp/.h | 0x467000-0x46866f | .rdata 0x522ed8-0x522fcf ("Environmental", "MUSEUM", "%s_xx.log", "Museum"); .bss 0x5472f0 (CIniFile g_MuseumIni, kept extern) | ctor 0x467000 (0x0c000000) | vtables 0x522ed8/f4, 0x522f00; ??_G 0x468650. 0x4672e0-0x467360 are the out-of-line copies of SimExternalData.h's unit-type inlines; other TUs call them. | 18/24 |
| PageLoadCareer.cpp/.h | 0x468670-0x46bc1f | .rdata 0x522fd0-0x52348f (vtables 0x522fd0/ec/f8, entry vtable 0x5230f8, "LoadCareer" 0x523484) | ctor 0x468670 (0x17000000) | The ??_G at 0x468c00 calls ~CReplayList 0x4708c0 (worker E's COMDAT). The entry ??_G is at 0x468bd0. Message 0x46a400 is the last function (0x1800 bytes). | 9/11 (UpdateInfo unannotated) |

## STUBs
* Transfer 0x466080 FillFlotillas: register allocation. `this` and the k offset are swapped, and n stays in a register. The structure is right.
* Transfer 0x4664f0 Message: the msg/id registers differ, and the common `return MenuGroup::Message` follows case 0xaaaa0005 in the original. Case order, if/else chains and a `default:` label do not change this.
* Museum 0x467480 LoadSides: the original computes the size with `lea edx,[eax*4]`; we emit `shl`. The other 0 diffs are registers.
* Museum 0x4676c0 LoadDescription and 0x467900 FillClasses: the per-case code duplication and the switch layout differ.
* 2026-11-11 tc5 pass: **LoadDescription 0x4676c0 MATCH** (566 bytes): the whole body (compare, language switch, ini load) written in each of the four arms, as FillClasses (cl cross-jumps the copies to one tail, leaving the per-arm ListItem and item reloads). PageMuseum 24/24; fullcheck still fails on order: ~CPageMuseum 0x468360 is deferred behind ??_GCMuseumScene, which c1xx generates after the destructor (codegen-recipes item 102).
* Museum 0x467a70 SelectClass: the list and index registers are swapped (28 bytes).
* Museum 0x467b40 ShowUnit: only the start is written. The rest creates a CUnit (CMission::AddUnit, FindPlatform, the TDC command 0x44) and steps the time.
* Museum 0x4683c0 Message: the msg/p registers are swapped, and the tail merging of the selection cases differs.
* LoadCareer 0x468c40 UpdateInfo (worker R): full body written (both branches, 29-argument sprintf, arguments mapped from the stack offsets). It is deliberately NOT annotated: at 38% similarity the global binder pairs it with 0x4693e0 and ResetAlpha then gets a reloc error. The original spills idx to [esp+0x1c] and caches sprintf/GetPrivateProfileInt/GetString(0x6ab) in edi/esi/ebx; ours shifts by 4 bytes from +0x7e.
* LoadCareer 0x4693e0 FillList (worker R): full body written (patrol lines from Patrols_0.cfg, save lines via GetFileWriteTime (0x4415e0; renamed from GetFileDate by worker BG, date/time locals now long), record lines, medals, the patrol in progress). STUB: register allocation differs from the start (zero in ebx, GetPrivateProfileInt cached in esi), frame 0x950 is right.
* LoadCareer 0x46a400 Message (0x1800 bytes, 0x1734-byte frame): still a placeholder.

## Idioms
* `char* m = GetString(..); sprintf(.., m, day, year)`: the string is fetched before the integer arguments are loaded.
* Division: `y = d / 10000; mo = (d - y * 10000) / 100` gives the magic multiply. Writing `d % 10000` makes cl use idiv.
* Re-reading `g_pGame->m_sim->m_career->...` in every expression reproduces the reloads. A local copy `int date = date0;` of an address-taken out value gives the extra stack copy.
* The order of the bool flag declarations decides their stack slots and init order (FillCategories). Use permutations to find it.
* Ctor store order: putting `m_escPage`/`m_closeOnFadeOut` first in the body reproduces the original order (CPageMuseum).
* The original inlines the list-item getter (`l->m_items && l->m_items[i] ? .. : ""`) with the index loaded first. Use an inline helper (`ListItem`), not the noinline `MenuListBox::GetItem`.
* `delete m_scene` on a class with a non-virtual dtor = call dtor + EngFree.
* CGame members 0x402a70/0x402aa0/0x402ad0 are thiscall (ecx = g_pGame). Game.cpp declares them as free functions.

## Requests
* MenuPages.h: replace the placeholder MENU_PAGE_CLASS entries for Transfer, Museum and Load_Career with `#include "Pages/PageTransfer.h"`, `"Pages/PageMuseum.h"` and `"Pages/PageLoadCareer.h"`.
* Game.cpp/Game.h: 0x402a70/0x402aa0/0x402ad0 are CGame members (thiscall). Export ShowGamePage, TraceMenuMessage and GetObj*. Name CGameE0 (dtor 0x4b4c20) and CGameB2E80 (ctor 0x4b2e80) in a header.
* GameShared.h CCareer: add m_1d9900, m_1d9908, m_1d990c, m_careers (0x1d9b28), m_baseName 0x1d9ced, m_flotSel 0x1d9e3c, m_base 0x1d9e4c, m_1d9e50 (double), m_1d9e60, m_flotList[8] 0x1fe9dc, m_nFlotillas 0x236350 and the flotilla records 0x236358 (0x7800 bytes each, see SFlotilla in PagesI_ext.h). CGameSim: m_7e4 units (+0x27b0/+0x27b4), m_7e8 sides (+0x9c/+0xa0), m_7ec (CMisUnitsConfig, +0x2c18), and the methods 0x4d90f0 and 0x4d8a00.
* SimData/SimExternalData.h: sh3.exe's out-of-line copies of IsSubmarineType, IsSurfaceType and IsLandType (0x4672e0, 0x467300, 0x467340) use the `if (..) return true; return false;` form (`mov al,1`). The header's `return a && b` gives `mov eax,1`. That is why PageMuseum.cpp does not include SimData.h.
* Declare the "Page loading" class (0x493160 ctor, 0x493ce0, 0x492f20) and 0x445b60/0x4445d0 (names invented: SetCampaignDate, ResetCampaignState) in a shared header.
* .bss: g_MuseumIni 0x5472f0 belongs to the museum TU; its dynamic initializer is not reconstructed.

## Tool
* `re/archive/tools/sh3_listing.py <TU.cpp> [substr]` (new) compiles with the build.json flags plus /FAsc and prints the listings.

## Worker R additions (LoadCareer)
* PagesI_ext.h: SPatrolI (0x6dd8, gameinfo SPatrol view: dates, real time, location/flotilla string ids, sub name +0x50, tonnage +0x70, kills +0x7c, saves +0x614c/+0x6dcc), SCareerRecI fields (+0x4 patrols, +0x128 name, +0x148 rank, +0x418 renown, +0x420 medals[10], +0x5c8/+0x5c9), CCareerI::m_patrols (+0x1d9944), m_subName (+0x236341), GetSavedFilesPerPatrol (0x4f8f80).
* PageLoadCareer.h: m_lines split into m_patrolLines[100][0x100] (+0x118), m_curLines[100][0x100] (+0x6518), m_saveLines[100][50][0x100] (+0xc918); size check unchanged (0x14656c).
* 0x53d2de: a table of 0x100-byte sub type names indexed [campaign*5 + flag] ("IIA" first); declared as g_SubTypeNames[][5][0x100], owner unknown.
* Tool: re/archive/tools/sh3_simmatrix.py prints the binder's similarity of chosen functions against chosen addresses (to see why an annotation binds wrongly).

## Worker Y (LoadCareer)
* No change: 9/11. Message 0x46a400 (0x1800 bytes, Ghidra ~600 lines: CIniFile rewrites of Careers/Patrols(_0).cfg, save-file date comparison via 0x4415e0, crew_config removal, 0x43dd70 confirmation boxes) is still a placeholder; not started for lack of budget. UpdateInfo/FillList untouched.
## Worker AA (LoadCareer)
* Message 0x46a400 written in full (switch e/4/2; inner cases 1c, 02, 07, 01, 05 in that source order; delete of patrols / saves with the GetFileDate comparisons, crew_config removal, ini rewrites, the 0xc9 net-state load of a save). STUB: register allocation (career in edi instead of ebp, frame slot sharing of the scoped date/time locals); 92% of instructions align; frame 0x1734 right. The medal copy in case 0xaaaa000e uses `imul 0x174` + `*4` in the original (also in FillList) - not reproduced.
* ShowCareerLoadError 0x46a3d0 is a member (ShowLoadError; `mov ecx, ebx` at its call).
* Local views: CCareerLC (gameinfo.h DeleteFiles 0x4e2200, DeleteCurrentCareer 0x4efe80, LoadCareer 0x4fe8d0, SetDatesForCareer 0x4ff730), CEntryListLC::Remove (0x456fb0, TNodeList<>::Remove). Request: add these CGameInfo methods to GameShared.h, and a Remove on CReplayList (PageReplay.h).
* Idiom: buffer stack order is NOT declaration or name order (tool re/archive/tools/sh3_declperm.py shows permutations do nothing); scoping scalars in blocks changed both the scalar slots and the buffer order.
* UpdateInfo / FillList untouched.

## Worker AO (LoadCareer): 9/11 (unchanged)
* Medal copies (Message case 0xaaaa000e, FillList): `for (int m = 0; m < 10; m++) g_PlayerMedals[m] = CareerI()->m_careers[career][k].m_medals[m];` - cl unrolls it and gives the original `imul 0x174` + `*4` addressing (Message alignment 69% -> 72% with --regs, 87% plain).
* Message 0x46a400 frame: original buffer order (low to high) ini, date, dirA, path, dirB, sav, mpDir; ours ini, dirA, date, path, sav, dirB, mpDir. Same use-weight rule as Uboat ShowBoatType: one extra dirB reference (`dirB[1] = 0;`) swaps dirB/sav into the original order; date/dirA/ini are near-tied (one extra date use puts date below ini). `int type = *(volatile int*)&e->m_10;` reproduces the original reload of e->m_10 (helps 0x324) but was not kept (the career/list edi/ebp swap and the scalar slots still differ).
* UpdateInfo 0x468c40 (still unannotated): the original spills idx to [esp+0x1c] at once and reuses esi for GetPrivateProfileInt in the then-branch, keeps idx in esi in the else-branch (idx*0x6dd8 / idx*0x5d0 strength-reduced into esi/ebx), and keeps sRenown (0x6ab) in ebx, then reuses ebx as a zero register (`xor ebx, ebx`) for the 0 arguments and the m_focusable = 0 stores. Ours: sprintf in ebx, GetPrivateProfileInt in edi, idx in esi.

## Worker BE (LoadCareer): 9/11 -> 9/12 (UpdateInfo annotated; no new MATCH)
* UpdateInfo 0x468c40 is now annotated as `// STUB:` directly above its definition; the binder pairs
  it correctly (38%, 1224 bytes; regdiff 81.5% aligned). Before, the annotation sat 4 lines above the
  definition, so it bound to the inline FindGameObjectI. Open: the same register and slot allocation as
  noted by AO (idx spill, sRenown in ebx, zero register).

## Worker W20 (LoadCareer 9/12, unchanged; item 20 pass)
* UpdateInfo 0x468c40: one extra reference to `sRenown` in the then-branch (dummy store) moves it to ebx and sprintf to
  edi as in the original: regdiff --regs 42.9% -> 80.5%. What is left is the idx split (the original stores idx to
  [esp+0x1c] at once and gives esi to GetPrivateProfileInt in the then-branch; frame 0x468 against our 0x464).
  Combining it with one idx reference fewer (`sprintf(section, .., e->m_patrol)`) is worse (68%). Declaring the string
  locals once at function scope and assigning them in both branches (C style): sRenown alone no change, all 16 or the
  11 constant strings 65-66%. No equivalent single-reference form found; not kept.
* Message 0x46a400: the ebp/edi swap of `career` against m_list/zero/sprintf is region-local (case 0xaaaa000e) and
  career has 20+ references there, so a +-1 calibration cannot flip it. Not attempted further.
* FillList 0x4693e0: the original never caches sprintf (every call through `[__imp_sprintf]`) and keeps 0 in ebx
  from the list-clearing loop on; ours caches sprintf in ebx and uses edx for 0 there. +1 and +3 zero references at the
  top change nothing (45.4%); one sprintf fewer (calibration: wsprintfA for the section name) gives 49.8%. Region
  allocation (the import is cached per loop region), not a single count.

## Logic audit (worker LA, PageLoadCareer 9/12 -> 9/12)

Method: `E:\SH3\build\w_audit\audit.py` (scratch, removed) compared per STUB the call targets and their order, immediates, field displacements, globals/literals (by content) and branch kinds of our object against the original; "fingerprint identical" means no difference in any of them. Differences were then read side by side in the disassembly. "unverified" = the fingerprint differs and was not read by hand in this pass.

* Logic fixed: Message 0x46a400 delete-patrol test is `m_sel >= 1` (cmp 1 / jl), was `> 0` (3829 -> 3810).
* UpdateInfo 0x468c40 (+1 `sRenown`): not retried in this pass.

STUBs: 1 logic-verified (FIXED = verified after a fix this pass), 2 unverified.

| STUB | function | logic | checked | remaining difference |
|---|---|---|---|---|
| 0x468c40 | UpdateInfo | verified | LA2: calls identical (56, same order), displacements and jcc kinds identical; 0x51da7c is the "" literal (ours has it too); the two long format strings and the g_SubTypeNames reads match; 8 vs 6 zero immediates = the original's zero register | register (idx spill, sRenown, zero register) |
| 0x4693e0 | FillList | FIXED | LA2: four branches had their arms in the wrong order (the original tests `!= 0` first): `if (m_curPatrol != 0) SetSelection(..) else m_sel = 0`, `last = cur != 0 ? cur - 1 : 0`, and both name ternaries `cur != 0 ? m_name : g_PlayerName`; jcc kinds now identical. Calls differ only in sprintf caching; one CareerI() chain fewer (ours keeps the career pointer in ebx across the GetPrivateProfileInt calls of the saves-loop sprintf, the original reloads it), one extra 0x6400 add | register / CSE |
| 0x46a400 | Message | FIXED | manual: delete-patrol loop, vcall 0xa0 + Remove args; `m_sel >= 1` (was `> 0`) | block duplication (original keeps two copies) / register |

## Logic audit, second pass (worker LA2, PageLoadCareer 9/12 -> 9/12)

Method as in PageUboat's "Logic audit, second pass" (E:\SH3\build\w_ucl3\audit.py, removed).

* Logic fixed: FillList 0x4693e0, block order of four `== 0` / `!= 0` tests (see table); regdiff alignment 74.9% -> 76.0%, jcc kinds identical. STUBs: 3 verified, 0 unverified.
* UpdateInfo 0x468c40: verified; the +1 `sRenown` form was not found in this pass either (not retried beyond reading the branches: the then-branch passes GetString(0x6b0) inline, the else-branch through `sTonnage`).

## Behaviour fixes (logic errors corrected)

Checked by worker BF against the disassembly and the previous source (git snapshot 7224d81).

* None. The two FIXED rows of the logic audits are shape-only. They behave the same before and after the change:
  * FillList 0x4693e0: four `== 0` / `!= 0` tests now have their arms swapped:
    * `if (m_curPatrol != 0) .. else m_sel = 0`
    * `cur != 0 ? cur - 1 : 0`
    * the two name ternaries
  * Message 0x46a400: `m_sel > 0` became `m_sel >= 1`. m_sel is `int`, so the two are the same. 0x46ae7a has
    `cmp dword [eax+0x110],1` followed by jl.
## Worker W29B, item-29 re-audit (2026-11-04): LoadCareer 9/12 (unchanged)
* UpdateInfo 0x468c40 (+1 `sRenown`), re-checked against the original's slots: the original's frame is 4 bytes larger
  (0x468 vs 0x464) because `idx` gets a stack home at once (`mov [esp+0x1c], esi`, 0x468cb4) and is read from it as the
  sprintf argument (`mov ecx, [esp+0x28]` with 0xc pending, 0x468e7f); sKills 0x50, sPatrols 0x3c, sRenown in ebx,
  the list node at 0x08. These reads are the source's variables (idx, sKills, sPatrols, sRenown, the e node);
  no argument slot of the long sprintf reads a different variable than ours. The difference stays an allocation
  (idx spilled + sRenown in ebx vs idx in esi), no real-reference form found; still STUB.

## Worker CJ (2026-11-10): LoadCareer 9/12 (unchanged)
* Message 0x46a400, delete-patrol loop (`for (k = n - 1; k > m_sel; k--)`): `m_entries.Remove(m_list->m_sel + 1)` is now
  written in both arms of `if (e->m_10 == 3)`. The original keeps two `RemoveItem(k)` copies (the k push is not hoisted
  above the branch, the copies differ in edx/eax) and shares only the Remove call; with one Remove after the if, cl
  hoisted `push k` above the branch and merged the copies. The loop region now aligns instruction for instruction
  (only the k slot differs, [esp+0x10] vs the original's 0x14). Byte diffs 3810 -> 3916: the loop head now gets a 7-byte
  alignment pad because our code before it is 0x11 bytes longer than the original's (the original's head at +0xbf8 would
  need 8 bytes and is not padded); this follows from the upstream register/slot differences. Shape only, no behaviour change.
* Frame map of Message (tool: align our listing's `_name$[esp+K]` with the original's displacement): buffers ini -0x1708,
  date -0x1308, dirA -0x1208, path -0x1104, dirB -0xd04, sav -0xc00, mpDir -0x800 (frame top relative) in the original;
  ours swaps date/dirA and sav/dirB. Every aligned buffer use maps to the same original buffer (no wrong-variable read);
  reference counts are identical in both (ini 20, path 14, sav 8, date 4, dirA 4, dirB 2, mpDir 2), so the swaps are the
  item-29 cross-size case. Scalars: original `this` at -0x1728 (frame offset 0x0c), ours -0x1714; both have 11 scalar slots.
* Not changed: the `LC_SAVE` address term order (original adds `m_14 * 0x20` before `m_patrol * 0x6dd8`): six spellings
  of the macro (`&..[0][0] + k*0x20`, `*(m_saves + k)`, `(p + patrol)->m_saves[k]`, char* casts) compile identically, so
  it is a scheduling/register consequence. `type = e->m_10` reload after the `m_sel == 0` test: not addressed (AO's
  volatile read reproduces it and stays rejected).

## 2026-11-10 eighth sweep (helper hB8): LoadCareer 9/12 (unchanged), no source change
* Re-verified UpdateInfo 0x468c40, FillList 0x4693e0, Message 0x46a400: sh3_audit (calls, imm, disp, consts,
  globals) differs only in the cached sprintf / SetPrivateProfileInt imports and the switch byte tables; a frame
  slot map (our /FAsc `_name$[esp+K]` operands aligned with the original's [esp+X] over runs of >= 8 aligned
  instructions) maps every local to one original slot in all three (no wrong-variable read). The
  remaining differences are register/region allocation as recorded above.
* Message: the original reloads `e->m_10` after the `m_sel == 0` test (0x46a7c3) where ours spills the test-chain
  load to [esp+0x20] at 0x46a722 (CSE of the earlier `!= 0/2/6` chain into `type`); not addressed.
* No new levers tried beyond the recorded ones; dead ends unchanged.

### 2026-11-12 tc6 pass (caller): PageMuseum fullcheck OK
* ~CPageMuseum 0x468360 in place: `if (CMuseumScene* p = m_scene) p->CMuseumScene::~CMuseumScene(), operator delete(p);`
  (FITTED; a delete-expression or an unqualified `p->~CMuseumScene()` makes c1xx generate ??_GCMuseumScene after the dtor IL,
  which then waits for it). Object span: ResetAlpha calls the TU-local non-static inline FindGameObjectMU (FITTED, on IsOrdMU's
  line) instead of PagesI_ext.h's `static inline` FindGameObjectI (a local COMDAT, +32 bytes). Code of all 24 functions unchanged
  (codegen-recipes item 103).

## 2026-11-12 tc7 pass (helper hA)
* Transfer 0x466080 FillFlotillas: 923 -> 960 bytes (original 951), exact 70 -> 113/238, n 74 -> 70. Kept: `int last = .. m_nPeriods - 1;`
  and start/end written in the `if` as Message case 0004 does (sh3.exe tests start before computing end, last computed first), and the
  name loop written `if (m_ids[i] != -1) {..} else {..}` (sh3.exe falls into the != -1 arm). Left: the end re-reads CareerI() (sh3.exe
  reuses the start's pointer), -1 cached in ebp where sh3.exe caches 0 in edi, and the -1 arm + exit(0) block placed before the
  latch instead of after the ret. ~40 forms (CCareer* c locals, last/start/end locals and orders, nested ifs, continue, scopes): no better.
