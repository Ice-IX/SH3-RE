# TU map 0x46bc20-0x4708bf (worker K)

These are the unstarted pages from worker E's range. Shared declarations are in `PagesK_ext.h`.

| TU file | code | .rdata / .data / .bss | anchor | evidence | sh3match |
|---|---|---|---|---|---|
| PageEffects.cpp/.h | 0x46bc20-0x46c2ef | .rdata 0x523490-0x52355b (CGameEventListener vtable 0x523490, page vtables 0x5234a0/b0/cc/d8, float 1.001f 0x523558); .data 0x53cbb0-0x53cbbf (pointer table); .bss 0x547420-0x54750f (fade quad, 4 x 0x3c) | ctor 0x46bca0 (0x02000000) | StartFade 0x46bc20 and Refresh 0x46bc60 are inline members; 0x46bc80 is ??_G of CGameEventListener (second base at +0x108); the jump table of Action sits at 0x46c150 | 10/11 |
| PageCampaign.cpp/.h | 0x46c2f0-0x46d56f | .rdata 0x52355c-0x52366b (vtables 0x52355c/78/80, the Notepad strings, "Campaign" 0x523660) | ctor 0x46c2f0 (0x18000000) | ResetAlpha 0x46d4a0 is the last function | 7/8 |
| PageAcademy.cpp/.h | 0x46d570-0x46f18f | .rdata 0x52366c-0x52382f (vtables 0x52366c/88/90, course names, NavalAcademy paths, entry vtable 0x5237a0, "Academy" 0x523814, "NavalAcademyManual") | ctor 0x46d570 (0x19000000) | Refresh is ICF-folded into 0x48f060 | 7/10 |
| PageSaveInGame.cpp/.h | 0x46f190-0x4708bf | .rdata 0x523830-0x5239bb (allowed save-name chars 0x523830, vtables 0x523894/b0/b8, Replays/SingleMissions/ModalMsg/.msf/.dte/crew_config strings) | ctor 0x46f190 (0x1a000000) | Message 0x470310 is the last function; ~CReplayList 0x4708c0 follows (worker E) | 18/19 |

## STUBs
* Effects 0x46c160 OnEvent: only `push esi` is placed one block later (17 bytes). Eight structural variants tried.
* Campaign 0x46c550 NewPatrol: the growth loops match apart from one eax/ecx swap. The date block differs: the original caches g_pGame in ebx and keeps idx in ebp.
* Academy 0x46deb0 Action: register permutation only (the constant 1 is in ecx in the original).
* Academy (worker R): LoadPageImages 0x46d790, FillCourseList 0x46db80 and ResetAlpha 0x46ec10 MATCH.
* Academy 0x46df70 StartExam (STUB, worker R): structure right (start date, equipment slots M01..S03 written to Main.cfg/PLAYER_SUBMARINE, .mis path, PrepareCareerStart/CheckCareerStart); the equipment-table address operands are commuted ([off+career] vs [career+off]) and the path block uses other registers.
* Academy 0x46e650 Message (STUB, worker R): switch order (BUTTON_CHECKED, BUTTON_RELEASED, FOCUS_RECEIVED) and frame right; the original keeps id in ebx, reuses ebx as 0 and reloads id from the argument before the common return.
* SaveInGame (worker R): FillList 0x46f4c0, QuitGame 0x46f8c0, AddName 0x46fc60, ResetAlpha 0x46fd60, SaveReplay 0x46fed0, SaveGame 0x46ffa0, SaveCareerGame 0x4700f0 MATCH; Action 0x46f830 now matches too.
* SaveInGame 0x470310 Message (STUB, worker R): 8 bytes. The `m_12c->m_state = 0` of the replay branch (case 3) and of case 0 are cross-jumped the other way round (ours: replay jumps into case 0; original: case 0 jumps into the replay branch). Moving case 0 before case 3 is worse.

## Idioms
* `WCHAR buf[MAX_PATH / 2] = {0}` (used as `(char*)buf`) reproduces `mov word [buf],0/dx; rep stosd; stosw`. `char[MAX_PATH] = ""` gives a byte store. Used in Campaign Message and SaveInGame SetupDirs.
* The written-out `((CCareerK*)g_pGame->m_sim->m_career)` and an inline accessor `CareerK()` do not compile alike. The written-out form (the CAREER macro) made Campaign Message and SaveInGame SetupDirs match. The CareerK() form matched UpdateDescription and the growth loops.
* cl places pushes of callee-saved registers late only when no early `return` is taken before (nested ifs). Explicit inner `return false;` statements pull every push into the prologue (Effects Action/OnEvent).
* A three-float SetVec3 call reproduces the "z first" evaluation order. Arguments are evaluated right to left.
* `if (!(t > 0.0f))` gives `test ah,0x41; je`. `50.0f < x` gives `fld 50; fcomp st1`.
* Store order in the Action switch: `m_mode = 2; float t = m_timer;`, and each case without a `return` (cl tail-duplicates).
* Case order in source = code order. The jump table is sorted by value (Campaign: 04, 1c, 07, 02).
* Secondary-base overrides (CGameEventListener::OnEvent) get `this` = subobject (+0x108). The thunk ??_E 0x46bd40 comes for free.

## Requests
* MenuPages.h: replace MENU_PAGE_CLASS for CPageEffects, CPageCampaign, CPageAcademy and CPageSaveInGame with `#include "Pages/PageEffects.h"`, `"Pages/PageCampaign.h"`, `"Pages/PageAcademy.h"` and `"Pages/PageSaveInGame.h"`.
* game/gameinfo.h: CGameEventListener is declared there and in PageEffects.h. PageEffects.h guards it with `SH3_CGAMEEVENTLISTENER_DEFINED`. Move the class to one shared header, or add the same guard in gameinfo.h.
* GameShared.h CCareer (or include gameinfo.h's CGameInfo): add m_patrols 0x1d9944, m_curPatrol, m_nPatrols, m_careers, m_nCareerSlots, m_1d9904 (days in port), 0x1d9cec, 0x1d9cf7, 0x1d9e48, 0x236341, 0x281838, and the members 0x4dbfa0 (args idx, career, CIniFile*, flag; gameinfo.h's order differs), 0x4e0770, 0x4f0250, 0x4f02c0 and 0x4f05c0. See SPatrolK/CCareerK in PagesK_ext.h.
* Name the worker C utilities 0x4412d0, 0x440900, 0x4447f0, 0x442a80, 0x43eca0 and 0x440f10, and the 0x67000000 page methods 0x435300 and 0x435950 (CGame::m_100), in a shared header.
* g_daysAtBase 0x5f5fc8: the name is invented.
* sh3match: a referenced inline COMDAT (MenuPage::Action) can bind to STUB addresses. Consider not binding it when an exact match exists elsewhere (menubase 0x4d6460).

## Worker R idioms
* IsCampaignOver (declared `int`, CareerUtils.h) is tested with `test al,al` in SaveInGame: call it as `((bool (*)())IsCampaignOver)()`; the call target stays the same symbol.
* A local `CIniFile ini; CIniFile* cfg = &ini;` gives the vtable-dispatched calls (Academy LoadPageImages); calling `ini.X()` directly devirtualises (Academy ResetAlpha uses that form).
* `key[20]` (not 12) gives the Academy ResetAlpha frame; locals in different blocks share slots (SaveCareerGame: the args struct in its own `{}` block).
* `24.0 * (Random32() * 2.3283064365386963e-10)` keeps two fmuls; `Random32() * k * 24.0` folds the constants.
* Explicit `log->~CLogbook();` on the career's log book reproduces the inlined dtor with the vtable store (Academy ResetAlpha emits CLogbook's vtable 0x5237a4).
* Message handlers: when cases end in `return MenuGroup::Message(msg, id, p)` inside a `case id:`, cl pushes the constant id.
* PagesK_ext.h additions: SPatrolK m_saves/m_nSaves, CCareerK m_equip[7] (+0x1d9e68), m_log2 (CLogbook, +0x1da36c), m_1da37c, m_equipCats (SEquipCatK, +0x1ffaf0), SaveCrewFile/GetSavedFilesPerPatrol/SetCrewConfig; the multiplayer game state views IGameStateK/IMissionWriterK (GetMultiplayerMaster()->GetState15()), SSaveDateK (0x4aa220/0x4aa390, dtor ICF 0x4c4d80), g_AcademyResults/g_examPassed, CMisUnitsConfigK, ListItemK, ShowGamePage/SendCommand decls.
