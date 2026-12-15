
## Network pages (2026-11-04, relink agent, for the sh3.exe IAT evidence)
* PCH: compiled /Yu against Pages/StdAfx.h **with `<string>` added** (private snapshot), PageComLobby
  goes 32 -> 33/33 (GetRowText: `c_str` through the msvcp71 import) and PageNetLobby 29 -> 30/31
  (`logic_error::what`). Without `<string>` nothing changes. Requested from the Pages agent
  (StdAfx.h and the users list are shared); not applied yet.
* PageNetSession.cpp: its local `CListBoxH` copy replaced by `#include "PagesL_ext.h"` (same line
  count; 57/61 unchanged) so it can become a PCH user; as a /Yu user it does not gain a match.
* NetResults/NetClassament `Compare`: logic checked; cl places the merged strcmp mismatch tail after
  the last case (sh3.exe: after the first). Case orders, a forceinline helper and a single-return form
  change nothing.
* NetSession `SaveScrollOrigin` 0x485160: sh3.exe keeps `players` in ebp and calls EngAlloc through
  the IAT each time; ours keeps `players` in edi (spilled) and caches the EngAlloc pointer in ebp. Every
  `players` use matches (item 29: no wrong-variable read found).

### Network pages, second pass (2026-11-09, net-pages worker)
* **Behaviour fixes: none.** Every remaining DIFF was checked against sh3.exe: constants, compares,
  call targets and arguments, and fields all agree. The new matches are shape only.
* **Shape (new MATCH):**
  * item 21 (an `int` local for a string id passed to GetString):
    * NetLobby FormatRow 0x482220 (`i198`, `it`);
    * NetSession UpdateInfo 0x4827c0 (`t`, `a4`, `ac`);
    * NetSession FormatRow 0x4850d0 (`side`).
  * NetSync ResetAlpha 0x485910: `IBaseObject* obj = this; mgr->RegisterObject(obj)`, the same form
    PageNetSession::ResetAlpha uses.
  * /Yu with `<string>` (StdAfx.h, done by the Pages agent): NetLobby `logic_error::what` 0x481010 and
    ComLobby GetRowText 0x48c810. Both TUs are now PCH users.
* **Emission order, PageComLobby (4 -> 0 inversions) and PageNetLobby (3 -> 0), third pass 2026-11-09:**
  * **MenuStr (accessor, allowed).** In sh3.exe, FormatRow, RemapText and OnNetEvent of ComLobby are
    deferred: only Compare and ResetAlpha are compiled in place, followed by the TU-end leaves SortPred
    and swap. Those three are exactly the functions that call GetString, so they are written with
    `MenuStr(id)`, the menuruntime.h PCH inline for `g_MenuStrings.GetString`, which compiles to the
    same code. NetLobby's RemapText uses the same form.
  * **NetLobby FormatRow is `inline` (out of class), from evidence.** sh3.exe emits it right after the
    in-class virtuals, in vftable declaration order, before SaveScrollOrigin. Its literals
    (0x525240/0x525270) come after the model vftables in .rdata, and .rdata literal order follows code
    emission. That is the vftable-only-inline-virtual position; an in-class body would put its literals
    first.
  * **ListModel.h, FITTED.** The TListModel ctor ends with `Sort(-1)`. It emits no code, because
    `m_sortCol` was just set to -1. It makes `??0TListModel` wait for Sort, so the ctor (the first user
    of TListModel's vftable, and so the trigger for GetVersion/GetRowText/GetSelection) is compiled
    after Sort and Message, as in sh3.exe.
    * Cause: c2 compiles the template ctor standalone (an unreferenced COMDAT) as soon as its
      deps are done. That put the TListModel vftable-only virtuals one sweep before Sort.
    * Tried with no effect: ListModel.h in the PCH, an out-of-class ctor, an init list, an
      implicit ctor, a pure-interface base IListModel, and `__forceinline` ctors.
    * NetResults 6 -> 4 and NetClassament 7 -> 5 inversions with it (matches kept).
    * PageNetSession opts out with `#define LISTMODEL_NO_CTOR_SORT` (FITTED, on its line 5). With the
      `Sort(-1)` its Rebuild inlines Sort, which costs 6 matches; the address-of form
      `(void)&TListModel::Sort` does the same.
  * The model ctors stay in-class. The earlier late-ctor (ctlate) move was reverted: with `Sort(-1)`
    it put SaveScrollOrigin after `??_G`.
  * **NetLobby OnNetEvent, FITTED.** sh3.exe defers it, but it calls only out-of-line functions
    (IsActive 0x4cebd0, Open, ShowNetError). No header inline fits, so `(void)&MenuStr;` (no code)
    stands for the missing PCH reference.
* **NetLobby object span:** NetLobby's Refresh called the *static* `FindGameObjectH` (PagesH_ext.h).
  Its 0x1b-byte local copy sat at the head of the object and pushed the layout 0x20 past the range
  end. It now calls the PCH's non-static `FindGameObjectL`, which has the same body. Both TUs pass
  fullcheck (NetLobby obj 0x48245d / end 0x482460; ComLobby 0x48d1cd / 0x48d1d0).
* **0x4856b0 (WriteBytes) is NetSync's own COMDAT.**
  * Its address lies between NetSync's `??_E` (0x4856a0) and `??_G` (0x485700) CPNSTextMessage.
  * Its callers are SaveMsgs (0x495f4f..) and MisContacts (0x4b3...); NetSync never calls it, and no
    inlined copy of its body exists in NetSync.
  * So sh3.exe's NetSync compiled a header stream inline standalone, unused, and the linker kept that
    copy for the later callers by name.
  * **Resolved 2026-11-10** with the archive-helper unification (re/archive/docs/alias-decisions.md "Archive
    helpers"): the helpers are one class, `CNetStream` (Pages/NetStream.h, invented name), WriteBytes
    is an in-class noinline body there, and NetSync emits it through `(void)&CNetStream::WriteBytes;`
    in CPNSTextMessage::Serialize (**FITTED**: no real reference found). 0x4856b0 MATCHes; NetSync is
    35/35.
  * **Still open for a full object:** NetSync's emission order (9 functions out of address order, the
    same before the unification; /Yu with the current StdAfx.h does not fix it: the CPNSTextMessage/
    TObjectCreator inlines and the stream helpers still come in a different order). fullcheck: span
    fits (0x486446 / 0x486450), order fails.
  * **Order analysis (2026-11-10, scratch copy, nothing applied).** sh3.exe compiles only Refresh,
    DrawLines, Draw and Clear in place. Then comes the leaf block: GetCreator, GetName, GetID,
    GetInterface, GetObjectType (= TObjectCreator::GetType, ICF), CreateObject, ??_E CPNS, WriteBytes
    and ??_G CPNS. Everything from the ctor on is in the end phase.
    * .rdata order agrees: INetTextSink vftable, CPNS vftables, "CPNSTextMessage", the TObjectCreator
      vftable, the CPageNetSync vftables, then HandleMessage's literals.
    * So every function after Clear uses something not yet compiled. Most of them only use the PCH
      operators new/new[]/delete/delete[].
    * In our /Yu compile, c2 compiles the PCH operator inlines in the middle of the TU, and where
      depends on what comes before:
      * at the top, with `<math.h>` included at the top;
      * after Clear, with `<math.h>` moved to IsOutOfRangeA;
      * after ResetAlpha, with PageNetSync.h in the PCH.
    * The functions after that point are compiled in place, so the original order cannot come from
      TU-local edits alone.
    * Inversions under /Yu (8 with the current StdAfx.h):
      * 7 with a NetSync-only PCH of StdAfx.h + `<math.h>` + PageNetSync_ext.h + PageNetSync.h. This
        defers ctor, dtor, SaveScrollOrigin, SendText, AddLine, AddText, IsOutOfRange*, Message,
        Action and HandleMessage as sh3.exe does.
      * 8 with CPNSTextMessage also moved into that PCH.
      * 8 with CPNSTextMessage's inlines moved out of class to the TU end.
    * Still unexplained:
      * ResetAlpha, SetLineText and RemoveLine stay in place;
      * the TObjectCreator member order (sh3.exe GetCreator first);
      * GetID/GetInterface before the ctor;
      * Serialize(SIDNet*) and ReadStr in the end phase;
      * the mid-end-phase ??_G TObjectCreator / ??_G CPageNetSync.
  * **Richer-PCH trial (2026-11-10, measurement only, rejected).** All 83 Pages TUs were compiled as
    /Yu users under five PCH compositions; details and numbers are in re/archive/docs/pch-survey.md
    "Pages richer-PCH trial".
    * C1 (+ PageNetSync_ext.h) and C2 (+ MenuPages.h) break 21 and 37 compiles respectively.
    * Under Cm/C1b, the 23 current users are unchanged; NetSync improves 9 -> 7 inversions.
    * Other TUs made users get no fullcheck gains and lose 2-3 matches (PageVideosettings 0x471cd0
      among them).
    * NetClassament is unchanged everywhere; NetSession is better as a non-user.
    * Result: no StdAfx.h change and no NetSync-specific PCH; NetSync stays a non-user.
* **Still open:**
  * Compare 0x48f120 / 0x48d760: probes show cl always merges the strcmp mismatch tail onto the
    *last* strcmp. Tried: case orders, `?:`, `if` / return, a shared `r`, reversed operands, an
    if-chain, and a `0 > strcmp` form (build/netpg p1/p2 probes).
  * NetSession CreateObject 0x483280: sh3.exe calls the out-of-line `CGameSettingsMessage(bool)` here
    but inlines it in SendSettings.
  * NetSession SaveScrollOrigin 0x485160: register allocation (see above).

### Network pages, fourth pass (2026-11-09, NetResults/NetClassament worker)
* **Compare 0x48d760 / 0x48f120: MATCH (shape).** `case 0: break;` inside the switch, `default: return
  false;`, and column 0's `return strcmp(pa->m_name, pb->m_name) < 0;` after the switch (Classament:
  `if (!pa || !pb) return false;` first). c2 then lays the column-0 block first and merges the strcmp
  mismatch tail (sbb/sbb/setl) onto it, as sh3.exe does. Logic unchanged (col 6 / out of range still
  false). Probes (build/nrc, deleted): every return-per-case form, `?:`, int/bool join variables, helpers,
  function pointer, case orders and flags keep the tail after the last strcmp; only forms where column 0's
  strcmp follows the other cases in the IL (goto to a label after the switch, or break + compare after)
  reproduce it.
* **Both TUs are /Yu users now** (SH3/build.json). GetSideText uses `MenuStr` (PCH inline, same code).
* **StdAfx.h `<algorithm>` before `<string>`, FITTED.** Any STL header between PagesL_ext.h and `<string>`
  (`<algorithm>`, `<xutility>`, `<list>`, `<map>`, `<memory>`) moves the merge of PCH inlines and template
  instances: the vector<Entry> chain (construct, _Uninit_copy, _Uninit_fill_n, _Ucopy, push_back) then
  lands one end sweep later, as in sh3.exe, and `copy_backward<CResultEntry*>` inlines
  `_Copy_backward_opt` (44 bytes, deferred after FormatRow = sh3.exe 0x48dae0). STL before PagesL_ext.h,
  or `<string>` first, does not do it. Order of the other 21 users: 0 inversions before and after.
* **GetItem out of line** (both TUs, plain member definition at its annotation): sh3.exe emits it among
  the STL instances (after _Uninit_fill_n / _Make_heap), not with the other in-class model virtuals.
* **NetResults IsEnemySide, FITTED:** `(void)&MenuStr;` (no code) defers it past the TU-end leaves, as in
  sh3.exe (it calls nothing; the original was probably a PCH-header inline: an inlined inline is still
  emitted, 34 bytes, and RadioReports calls it by name).
* **Results:** NetResults 39/39, Classament 36/36.
  * NetResults: the object order is the original's. fullcheck still flags 0x48d6c0 because the report
    binds 0x48dae0 to the unreferenced leaf `_Copy_backward_opt` (byte-identical to `copy_backward`,
    which is the real, referenced copy at the right place; /OPT:REF drops the leaf). This is a binder
    tie-break, not a source issue.
  * Classament: 2 inversions left. `_Destroy`@vector<Row> 0x48f9e0 is emitted before `_Insert_n`, and
    `_Tidy`@vector<Row> 0x48fb60 before `_Sort`. In sh3.exe both come one end sweep later. Tried with no
    effect: a Row dtor, ctor, copy ctor or operator= (private copy of ListModel.h only), no ctor
    `Sort(-1)`, a model dtor, a typedef for the vector, and insert for push_back.

### Network pages, netpg2 pass (2026-11-10)
* **PageNetClassament passes fullcheck** (36/36; it had 2 inversions). ListModel.h `TListModel::Row` gained a FITTED
  `static void operator delete(void* p) { ::operator delete(p); }`. It emits no code, because `??_GRow` inlines it. It makes
  `??_GRow` wait for a later-IL member, which moves only the destroy path one end sweep later:
  `vector<Row>::_Destroy` now follows `_Insert_n<CClassEntry>`, and `_Tidy` follows `_Sort`, as in sh3.exe.
  NetResults, NetLobby and ComLobby keep all their matches and pass fullcheck (codegen-recipes item 61).
* **PageNetSession 59 -> 60/61.** CreateObject 0x483280 now MATCHes. `CGameSettingsMessage(bool)` is a plain out-of-line ctor
  at its address, so the creator calls it. SendSettings and ResetAlpha use a FITTED `__forceinline` default ctor (same body),
  as sh3.exe inlines it there.
  * FormatRow is now `inline` (FITTED, the NetLobby evidence) and is emitted after the in-class model virtuals.
  * The object references the same 85 imports. The 55 phantoms are unchanged, but `basic_string::operator=(const char*)`
    now comes last in the symbol table because FormatRow is compiled late.
  * Still open:
    * SaveScrollOrigin 0x485160 (STUB): one dummy `players` reference after the last allocation gives sh3.exe's
      allocation exactly, but no code-neutral form was found.
    * Emission order (LIS 43/59). Measured levers, not applied:
      * user-declared `INetEventSink() {}` (NetSettings.h) plus `CNetPageObject() {}` put the ctor in place;
      * ctor/dtor of CNetPageObject as out-of-class inlines around GetInterface/the page ctor place GetObjectType/GetID
        and defer `??_GCNetPageObject`;
      * with both, LIS 46/59.
    * Unexplained: the TObjectCreator leaves before GetInterface, the adjustor thunks right after their ctors, and
      WriteShort/ReadShort after Serialize (cl-emission-order.md, "Callee after caller ...").
    * The /Yu form gives the right TU-end structure but only 33 of the 85 imports, so NetSession stays non-PCH.
* **NetSettings 18 -> 19/21.** StartNetGame 0x40a480: SetDesc is written in each branch of the Command test (item 45). That
  gives the original's duplicated tails and its session/state registers.
  * CNetText::Serialize 0x4093c0 is still open. sh3.exe keeps `len` only in its slot. Per-arm returns, arrays, pointer
    copies and helper forms change nothing.
* **PageNetSync** (helper hS) is still at 9 inversions, and no change was kept.
  * /Yu with `extern "C" double __cdecl fabs(double);` instead of `<math.h>` gives 7 and keeps 35/35.
  * Adding the `MSGNET_CREATOR_GETCREATOR_FIRST` opt-in gives 6.
  * Defining GetID/GetInterface out of line as well gives 4, but costs the GetName binding.
  * Template members always follow all TU text, so the sh3.exe block GetCreator, GetName, GetID, GetInterface, GetType,
    CreateObject is not reachable.
  * Serialize(SIDNet*)/ReadStr would have to be defined out of NetStream.h.

* **PageComMain** (helper hC): 55/55 kept, adjacent inversions 8 -> 5, LIS 41 -> 48/55. The code is identical COMDAT by
  COMDAT. The changes are FITTED and order-only:
  * KERNEL_DEFER_OPERATORS, with EngOperators.h at the TU end;
  * the ATL headers split around the ctor and ResetAlpha;
  * RandomUnitL defined after EncodeField;
  * a no-code `(void)&RandomUnitL;` in Refresh;
  * LoadSave defined after Action.

  The remaining 5 need shared changes:
  * GrowBuffer<INSTRUCTION> before GrowBuffer<void*>: atlrx.h's non-dependent `CAtlArray<void*> m_stack` is instantiated when
    the template is parsed;
  * CAutoVectorPtr waits for late PCH operators;
  * two pairs that /Ob2 orders differently with the same code.

  Measured: a PCH with ATL first (plus `#undef StrDup`) and Game.h only, with /Ob2, gives 1 inversion: the volume-keyed pump of
  AtlThrow and the string-resource helpers. That would need per-file /Ob2, a per-TU PCH and build.json support; none of it is
  applied. Rule: the /Yu pump moves every PCH inline, not only ??_E. Templates were never pumped.

### Network pages, netpg3 pass (2026-11-10)
* **Per-TU options in build.json (tooling).** `sh3match.tu_options`/`tu_flags`: a `"tu_options"` entry keyed by the TU's path
  below the project (or its basename) adds `"flags"` (a `/ObN` replaces the project's), `"defines"`, and an own `"pch"`
  (`{"header", "source"}`, or false for none). buildtus, sh3match, the relinks and `clemit --build-json` all compile through it;
  TUs without an entry compile exactly as before.
* **PageComMain is compiled /Ob2** (SH3/build.json `tu_options`; the `SH3_COMMAIN_OB2` /Ob1 fallback was removed in cleanup C3). The evidence is in the code: sh3.exe
  inlines atlcoll.h's out-of-class CAtlArray members into the atlrx.h code. At /Ob1 that takes the FITTED explicit `inline`
  specializations, which are now dropped by the define; built /Ob1 without them, 19 functions differ. The code is identical COMDAT
  by COMDAT, 55/55 MATCH, the same 60 imports. Order: adjacent inversions 5 -> 3, LIS 48 -> 52/55. What is left is the
  `Pop`/`Initialize` pair, the GrowBuffer pair and `~CStringT`/`~CAtlREMatchContext`, all template-instance order. An early
  `sizeof(CStringA)` or `sizeof(CAtlREMatchContext<>)` changes nothing.
  * **Not a PCH user, on evidence.** A private PCH `atlstr.h + atlrx.h + #undef StrDup + ../Game.h` plus /Ob2 gives 1
    inversion: the ATL helper block (ACP thunks, AtlThrow, string resources) comes after DecodeField instead of around the
    ctor/ResetAlpha. The code is identical. But under /Yu the unused ATL inlines are not emitted, and the object loses 22
    import references, among them `__imp___resetstkoflw` and `__imp__wcscpy`. The IAT evidence places those two phantoms in
    this object (layouts/sh3exe_phantoms.json).
  * Other compositions measured: with `<windows.h>`/atlconv/atlexcept first, 1-2 inversions. With StdAfx.h, PagesL_ext.h or
    the TU's own headers in the PCH, 2-3, because ResetAlpha's FindGameObjectL becomes a PCH inline. With the specializations
    kept under /Ob2, 6. With /Ob1, the 19 code differences.
  * Removing the FITTED order devices under /Ob2 makes things worse: without `(void)&RandomUnitL` 4 inversions, without
    `KERNEL_DEFER_OPERATORS` 4.
* **vftable slots (link agent's vftable_check).**
  * PageNetResults and PageNetClassament override `Action` and PageNetSync overrides `Back`, each with the body
    `MenuPage::X(..)`. The overrides are declared in the class headers and defined at the TU ends, with no annotation.
  * Their sh3.exe copies are ICF-folded into CPageNetLogin::Action 0x486a30 and CPageRadioMessages::Back 0x477500 (vftable
    slots 9 and 31; the PageCaptainLog convention).
  * vftable_check: 3 -> 0 mismatched slots. Every other COMDAT is unchanged, the order is unchanged (0/0/9 inversions), and
    sh3recheck shows 0 losses.
  * Classament's ICF survivors (OnClose/GetFont/Draw) are the link agent's to re-check.
* **PageNetSession SaveScrollOrigin 0x485160 MATCH (61/61).**
  * The last statement is
    `if (m_118) { if (players == m_118) LinkMenuItemsV(..players..); else LinkMenuItemsV(..players..); }` (FITTED, same line).
  * The two arms are identical, and cl merges them after register allocation, so neither the compare nor the branch is left. The
    IL still has one more `players` reference after the last allocation. That is netpg2's calibration exactly: players in ebp,
    EngAlloc through the IAT, no spill slot.
  * Arms on `players` itself (`if (players) .. else ..`) do not work: cl propagates players == 0 into the else arm, and a
    `cmp/je/push ebx` select is left. Arms on a member (`m_open`) leave a dead byte load.
  * The object keeps its 85 imports.
* **PageNetSession order: no change kept (9 inversions, LIS 43/59).**
  * netpg2's levers (`INetEventSink() {}`, CNetPageObject ctor/dtor out of class around GetInterface and the page ctor) measure
    45/59 with 10 inversions. Not applied.
  * A /Yu PCH of `../Game.h` (with or without `<math.h>`) changes nothing: the STL headers after the PCH compile the PCH inlines
    early. A PCH holding PagesH_ext.h/STL changes the STL instance code (`_Unguarded_partition` 444 -> 1290 bytes).
  * **Phantom lead for the link agent.** The Pages StdAfx object (StdAfx.cpp compiled with the shared StdAfx.h) references 53
    of the 55 MSVCP71/MSVCR71 imports that layouts/sh3exe_phantoms.json gives to PageNetSession. The missing two are
    `bad_cast`'s copy ctor and dtor, from use_facet.
    * So the iostream COMDATs could belong to a /Yc object rather than to NetSession. NetSession as a /Yu user of StdAfx.h
      keeps 33 imports and 10 inversions.
    * Whether a /Yc StdAfx.obj could sit at the phantoms' IAT position is a link-model question.
* **NetSettings 19 -> 21/21 (helper hN).** No logic change; lines from 29 on keep their numbers.
  * CNetText::Serialize 0x4093c0: `unsigned int n = strlen(m_text) + 1, len = n; if (s->writing) s->WriteInt(n); else
    s->ReadInt(&len);` (FITTED split of SerializeInt).
    * The written value is a copy, so `len` is only address-taken, and cl keeps it in its slot.
    * One variable that is both written and read (`&len` to ReadInt, then WriteInt(len)) always gets a register, whatever the
      spelling (refs, pointers, structs, helpers: about 30 forms).
  * Broadcast 0x409a40: the `Message(0x1a463f73)` / OnNetEvent pair is a FITTED `inline SendNetEvent(item, ..)` with its own
    `if (!item) return;`.
    * Inside the loop that test is redundant; cl threads it into the loop test, and the rotated loop gets no alignment padding
      (as in sh3.exe's `while (m_head) delete m_head;` loops: ~CReplayList 0x4708ca, ~CMisUnitsConfig 0x4baaba).
  * Order unchanged: 2 inversions (SerializeBytes and CNetText::Serialize: the callee-after-caller question), so it is not
    promotable.
* **PageNetSync order: no change kept (9).**
  * In sh3.exe the slot at 0x485650 is 5 bytes (`mov ax,imm; ret`), which is the creator's GetType (ICF). So the leaf block reads
    GetCreator, GetName, [GetID, GetInterface], GetType, CreateObject.
  * CPageNetSync::GetObjectType (`xor eax,eax`) must be folded elsewhere.
  * No source structure tried puts template members ahead of the TU text.

## Logic audit and placeholder bodies (2026-11-10, SH3/Pages + Menu worker)
Tools run over every SH3\*.cpp, SH3\Pages\*.cpp (not PageBarracks) and Menu\*.cpp TU: literal_scan
(0 suspects), retscan (5 hits, all `FindGameObject` similarity bindings of the placeholder Message
stubs below, now gone), sh3_audit, plus an ordered constant/compare/call sequence diff of every
non-MATCH function against sh3.exe (scratch tool, deleted).
* **Behaviour fixes**
  * PageTorpedo Action 0x40de40: the two reload-indicator loops test `*m_848->m_groups[k].m_14 > 0.6f`;
    ours compared with 0.0f. Evidence: 0x40e2c1 and 0x40e31e `fcomp dword [0x51fa38]` (= 0.6f,
    0x3f19999a), `test ah,41h / jne` (false branch of `>`).
  * Placeholder bodies written from the original (the previous source returned
    `MenuGroup::Message` only, or did nothing):
    * PageLogs Message 0x4569f0 (button highlight, six page opens, 0x6000005 sets career m_1fea64);
    * PagePersFiles Message 0x465930; PageAwards Message 0x464900 and ShowAwards 0x464a60
      (medal list from g_PlayerMedals merged with every patrol's m_medals, restored afterwards);
    * PageUboatAces Message 0x464f00 and FillList 0x465130 (aces tonnage up to the career date,
      TakeBest ranking, at most 15 rows, player row last);
    * PagePatrolHist Message 0x463550 and FillPatrolList 0x463760; PageCareerHist Message 0x463a60;
    * PageHelp Draw 0x4733a0 (NotifyContextChanged unless g_b5449a8_y9, then MenuGroup::Draw if visible);
    * PageSingleMission LoadMission 0x4547f0 (CMission briefing, unit list fill) and Message 0x454900
      (mission start: g_LastMission, campaign mode/version and year from the selected unit, SetCampaignDate,
      SetCrewConfig, PrepareCareerStart/CheckCareerStart, Open 0x6b000000).
  * Checked and equivalent (shape only): DrawAttackView 0x4a7190 (AngleDiff operands evaluated in the
    other order, an extra `* 1.0f`, fastsin/fastcos call order), DrawScale 0x479bc0 and LoadPath 0x493a10
    (compare operands swapped, same predicate), PageMuseum Message (FillClasses reached by a tail jump),
    PageLoadCareer Message (SetPrivateProfileInt through a register-cached import), PageTransfer Message
    (5 / 2^32 folded), Game SetupSlot/AttachSlotModel (CSlotController::Set/SetLight and CreateCrewModel are
    the names of CCrewFigure::DrawRank/SetLight 0x5004d0/0x5003a0 and CreateFigure: alias only).
* **Shape (new MATCH):** PageFinal Message 0x455480 (item 21: `int id = ... + 0x2ee;` before the
  strcmpi/GetString); PageAwards ResetAlpha 0x464d30 and PageUboatAces ResetAlpha 0x4657a0 (item 21,
  `int m = g_startMonth + 0x2b2;`); PageSingleMission Message (`int t = GetYearPeriod(..);
  SetTextID(t + 0x1ad)`, the unit branch as the else arm) and LoadMission (list and selection in locals
  before the two inline item reads); FillPatrolList (the format string from GetString in a local first).
* **Left:** UboatAces FillList (48 bytes: unroll order of the patrol tonnage sum, two sprintf register
  choices); PatrolHist Message is byte-identical once ShowPatrol is real (the 4-byte placeholder keeps
  ecx, so cl drops the `mov ecx,esi` after the call; checked with a non-leaf placeholder).
* **Still unwritten (placeholders; ShowPatrol, FillText and ProgressBar::Draw were written in the second
  pass below):** PageReplay Message 0x470e10 and PageLoadInMission Message 0x471730 (replay / saved
  mission load: SSaveDate, CMission, Multiplayer.Master interface 0xab0220ba), PageMuseum ShowUnit
  0x467b40 (unit creation), MenuMovie CMenuProgressBar::Draw 0x44a2b0.

### PCH users, 2026-11-10
PageLogs, PagePersFiles, PageHelp and PageAwards became /Yu users (StdAfx.h on line 1, SH3/build.json).
All four now pass fullcheck (38 members OK).
* **PagesE_ext.h instead of PagesD_ext.h** (Logs, PersFiles, Awards). PagesD_ext.h includes `<math.h>` and
  `<stdlib.h>` after the PCH. Their inlines put operator new/delete first in the object, so `??_G` followed
  the ctor. With PagesE_ext.h, the PCH leaves and `??_G` come at the TU end, as in sh3.exe. PageAwards
  declares g_startYear/Month/Day itself.
* **PageAwards ResetAlpha** uses the PCH inline `FindGameObjectL` (PagesL_ext.h) for the game page lookup.
  This is the evidence: sh3.exe emits ResetAlpha 0x464d30 after `??_G` 0x464cf0, and the PCH inline is
  what defers it. The code is the same as the D header's static FindGameObject.
* **PageHelp LoadHelp, FITTED:** `(void)&MenuStr;` (no code) defers LoadHelp, and with it RemapText and
  SaveScrollOrigin, behind `??_G` 0x4736e0. sh3.exe's LoadHelp calls only imports and ReadSection; the real
  PCH reference is unknown.
* **PersFiles and Awards Refresh** are annotated at the folded 0x456e50 (ICF). fullcheck accepts them.

### Second pass, 2026-11-10: the remaining placeholder bodies and MenuStr
* **New bodies, written from sh3.exe.** Fields, string ids, formats and argument slots were checked
  instruction by instruction.
  * **CareerHist FillText 0x463c00: MATCH.**
    * The sunk-ship counts are read from `m_careers[last][i]`, where `i` is the flotilla loop's final
      index. The rest of the text uses `m_careers[career][last]`. This is sh3.exe's own index mix-up,
      kept as is.
    * The flotilla id of a one-transfer career is `m_flotillas[m_flotList[m_flotSel] - 902].m_id`.
    * The status line uses `""` as its sprintf format, as in sh3.exe.
  * **PatrolHist ShowPatrol 0x462500: 68%.** Its Message 0x463550 now MATCHes. What is left is shape
    only: the medal loop computes the medal string id before `GetString(0x7a1)`, and E[0] is held in a
    different register.
  * **MenuMovie CMenuProgressBar::Draw 0x44a2b0: ~30%.** The logic is complete:
    * frame;
    * caption, drawn only when it fits;
    * gradient fill along `m_dir`;
    * grey remainder.

    The first quad of the `!m_dir` case always uses the vertical formula, as in sh3.exe. What is left
    is the ebx/ebp choice for the 0 and 0.3f constants and the x87 evaluation order.
* **MenuStr (the menuruntime.h inline) for GetString.**
  * Evidence: sh3.exe evaluates these GetString calls as hoisted inline calls. In the big sprintf of
    ShowPatrol and FillText, every GetString runs first, right to left, into stack slots, and only then
    are the other arguments pushed. A direct call is evaluated in argument order instead.
  * Applied:
    * ShowPatrol and FillText;
    * PageFinal FillResults 0x455df0: MATCH;
    * a whole-TU sweep, with no TU losing a match, in PageAttackMap (UpdateTubeNames 0x474550: MATCH),
      PageMissionOrder (AddOrdersLogEntry 0x4769e0: MATCH) and PageTransfer (0x466440: MATCH).
  * Menu's NavMap, MapTools and RadioReports do not declare MenuStr, so the sweep skipped them.
* **Game.cpp:** the local `CSlotController` view was renamed to `CCrewFigure`, with `DrawRank` and
  `SetLight(SFigureLightSet*)`, which are the ConfigureMan.h names of 0x5004d0 and 0x5003a0. The line
  count is kept, and the matches are unchanged (329/335).
* **Now all-MATCH but failing the order check:** PageCareerHist (0x4639c0 is early) and PageAttackMap
  (0x474030). They are /Yu candidates, not tried.

### Third pass, 2026-11-10
* **PCH users PageCareerHist and PageAttackMap:** both pass fullcheck now, 40 OK in total.
  * CareerHist includes PagesE_ext.h instead of PagesD_ext.h (the `<math.h>` effect) and declares
    g_startYear/Month/Day itself.
  * AttackMap::UpdateMarker carries a FITTED `(void)&MenuStr;`. sh3.exe defers it behind `??_G`
    0x474450, but its body calls nothing that would explain that.
* **Last placeholder bodies, written from sh3.exe:**
  * **PageReplay Message 0x470e10: MATCH.**
    * Play: the replay's .dte (SSaveDate) gives the start date, game mode 5. Otherwise the .msf is
      written to the mission file, game mode 4, and the start date comes from the loaded CMission.
    * The play path runs the game-state command 0x65 with {dir, name, CMissionState+0x2c18}.
    * Delete asks with string 0x7b4.
  * **PageLoadInMission Message 0x471730: MATCH.**
    * Load: crew file, the .msf through the mission writer, command 0xc9, game mode 6.
    * Delete: string 0x7a7, the crew file and DeleteFiles, then the list selection is kept in range.
    * Its error box is a member `ShowLoadError()`, identical to CPageLoadCareer's (ICF 0x46a3d0, a new
      ALIAS).
    * The two 0x400 crew buffers are function-scope locals. sh3.exe gives each one its own frame slot.
  * **PageMuseum ShowUnit 0x467b40: MATCH.**
    * It resets the old unit (CMisUnitsConfig slot 11), copies a template CUnit of the mission
      (sea/air vs land range), adds it, and sets class, country, type, date and speed.
    * Altitude is 130 for 300..306, 0 for 0..105 and -40 for 200..203. Then SetupUnit, SendCommand
      0x44, and 100 steps of 1/60 s.
    * The SimData classes are TU-local views (CPlatform, CPlatformsLibrary, CMission, CUnit); the calls
      go through thunks. The type tests are TU-local `inline bool` range helpers, the
      SimExternalData.h form.
    * `StrDupMU` is SimExternalData.h's StrDup with its `__FILE__`/`__LINE__` (112) spelled out.
      FITTED: the header is not included here.
    * PagesI_ext.h's CMisUnitsConfig view gained `SetupUnit` (0x4ba530); its users are all in this
      scope.
  * **MenuMovie ProgressBar Draw: ~40%.** It now uses `double` difference locals (item 32), and the
    border is read per use.
* **MenuStr for Menu's NavMap, MapTools and RadioReports:** a TU-local MenuStr inline gains nothing.
  None of their GetString calls show the hoisting.
* **ALIAS 0x4769e0:** recorded in alias-decisions.md. It is one function under two names, not an ICF
  fold; renaming the Mission extern is a request to its owner.
* **Order-only fullcheck failures:** PageReplay (0x470940) and PageLoadInMission (0x471280...) are now
  all-MATCH. They are /Yu candidates, not tried.

### Fourth pass, 2026-11-10
* **PCH users PageReplay and PageLoadInMission:** both pass fullcheck now, 42 OK in total.
  * PageReplay::Refresh carries a FITTED `(void)&MenuStr;`. sh3.exe defers it behind `??_G` 0x470aa0;
    its body has no PCH inline.
  * PageLoadInMission needed no change.
* **Near misses, smallest byte_diffs first:**
  * PageAudioSettings Refresh 0x453f80: MATCH, with a `sVirtual* snd = g_pGame->m_sound;` local.
  * Tried without effect: SingleMission ResetAlpha, MenuCtlFactory CreateMenuButtonRow, PageLoading
    AddSegment (double locals, item 32: worse), Timer ctor (double locals: worse) and Game Activate
    (`UINT_PTR` locals).
* **All-MATCH TUs that fail fullcheck (first inversion):**
  * PageSetPlayerName: order ok, but the object ends 0x453145 against a member end of 0x4532d0.
  * PageNetSync: 0x4856b0.
  * PageComMain: 0x488270.
  * PageNetClassament: 0x48f770.
  * Menu SoundSM: 0x494a70.
  * Menu SaveMsgs: 0x4955e0.

## 2026-11-10 sweep (non-PageBarracks Pages, caller)
New MATCHes (sh3recheck per TU: 0 losses):
* PageMuseum LoadSides 0x467480: `int n = sides->m_count;` before EngAlloc (lea edx,[eax*4]; FITTED, codegen-recipes item 21).
* PageMuseum FillClasses 0x467900 and SelectClass 0x467a70: case 0 is `if (A) {body} else if (B) {body}` with its own copy of
  the body per arm instead of `if (A || B) {body}`. cl cross-jumps only the call tail (FillClasses); in SelectClass the extra
  IL references give list/index their original registers.
* PageRecognitionManual LoadClasses 0x4798d0: the same int count local as LoadSides (FITTED, item 21).
* PageCampaign NewPatrol 0x46c550 (TU now 8/8): the CareerUtils StartNewPatrol int locals for the four grown sizes, and the
  date/time arguments computed into locals before `g_daysAtBase = 0;` (the original's store follows the argument loads). FITTED.
* GroupComStatus Message 0x48d2a0 (6/6) and PageNetMain Message 0x4809e0 (8/8): `switch (msg) { case X: switch/if (id) ... }`
  instead of `if (msg != X || ..) return MenuGroup::Message(..)` / `if (msg == X) {..}`: the fallback goes where the original has
  it. NetMain also fetches the error title (0xbc2) into a local first at both ShowOK sites (as its Action).
Logic fix: PageInterior Message 0x4749a0: an unmatched BUTTON_PRESSED id returns 1 (the original never forwards it to
MenuGroup::Message). 65 -> 3 bytes; left: `mov ecx,esi` before the `push eax` of the shared SetupScreen tail (not ordinal; this->,
argument locals tried).
Dead ends: LoadDescription 0x4676c0 (per-case strcmpi copies give the original's layout but cache strcmpi in ebx; the original
calls it once), UpdateButtons 0x44dc50 (the original's zero is a CSE'd register used by the compares; no form found),
PageAcademy Action / CreateMenuButtonRow / CreateMapViews / DrawOrders (flat ordinal sweeps or swept forms), the title-bar
ResetAlpha family (0x451f90, 0x472c10, 0x44bdc0, 0x453940: zero cached in ebp; dropping single zero references and an ordinal
sweep do not change it), NetSettings Broadcast 0x409a40 (unpadded rotated loop: a probe shows that only a tail-recursion loop
is left unaligned by cl; no TRE form of Broadcast found), UpdateTips 0x473cf0, NavalAcademy Message 0x466d20, PageFore
Message 0x456790, UpdateAvailableFlotillas 0x442980 (an SFlotilla* local gives the original's date/g_pGame registers, 218 ->
192, not kept).

## 2026-11-10 second sweep (non-PageBarracks Pages, caller)
New MATCHes (sh3recheck per TU and over all SH3/Menu TUs: 0 losses):
* PageDeckgun Draw 0x478790: the range scale colour is `float color[4] = { 0.4f, 0.7f, 0.4f, 0.9f };` with `color[3] = 0.6f`
  for the dim case. The original's frame has a 12-byte unreferenced gap below `alpha`: the first three elements, which cl
  folds into the pushes (codegen-recipes item 46: a frame gap is a declaration). TU 10/10.
* PageNavalAcademy Message 0x466d20: no `MenuText* text` local; the text control is reached through the item pointer at the
  call (`MenuItem* it = ...; ((MenuText*)((char*)it + 0x3c))->SetText(..)`), which gives id/course/text their original
  registers (item 43). TU 6/6.
* PageMuseum Message 0x4683c0: every handled case `break`s to the one `return MenuGroup::Message(..)` (was a return per case).
  TU 23/24 (LoadDescription left).
fullcheck OK now (were all-MATCH but out of order): GroupComStatus, PageCampaign, PageDeckgun, PageNavalAcademy.
* GroupComStatus (FITTED): `#define KERNEL_DEFER_OPERATORS` on line 1 (plus a declaration of the placement `operator new` the
  menucontrols.h inlines need) and `#include "../../Kernel/EngOperators.h"` after the class headers: `??_GMenuGroup` waits for
  `??3` and comes last, after Action, as in sh3.exe. The static `FindGameObjectG` left an unreferenced 27-byte local copy that
  fullcheck counts; the TU uses its own non-static `FindGameObjectGS` (no copy).
* PageCampaign, PageDeckgun, PageNavalAcademy became /Yu users (SH3/build.json, StdAfx.h on line 1). Under the PCH `??_G` heads
  the end phase; the functions sh3.exe emits after it must use a PCH inline:
  * PageCampaign ResetAlpha uses `FindGameObjectL` (the PageAwards precedent); NewPatrol carries a FITTED `(void)&MenuStr;`.
  * PageDeckgun Action carries a FITTED `(void)&MenuStr;`; FtoU is `inline`, not `static inline` (no unreferenced copy).
  * PageNavalAcademy Message and FillCourseNames use `MenuStr(..)` for their computed GetString ids (ResetAlpha follows
    because it calls FillCourseNames).
No logic changes.
Dead ends (do not repeat): PageInterior Message 0x4749a0 (inline wrappers for GetMapView/SetupScreen, lib locals, `this`
copy, casts: still `push eax` before `mov ecx,esi`); title-bar ResetAlpha family (int/float/pointer types of the zero stores,
`0.0f` MoveTo arguments, the width as one expression: that spills the width as in sh3.exe but CSEs FontOf and still caches
0 in ebp); PageSingleMission ResetAlpha 0x454c60 (store orders, MenuStr, a 0..58 ordinal sweep: flat at 6); PageMuseum
LoadDescription (per-case item locals: ListItem is still merged after the switch; per-case strcmpi: 612 bytes); PageFore
Message (a fresh title local in the else arm: same code); PageShell Action 0x4119a0 (m_type/m_04 store order and forms);
PageUboat LoadEquipPictures (key/section sizes, uv per loop, pos/uv shared); PageTDC LoadSalvos (declaration orders, name
local); PageEffects OnEvent (nested ifs, local orders); Game Activate 0x409330 (if/else, early return, inline StopTimer
helper); Timer ctor 0x4024c0 (statement orders, loop); PageLoading AddSegment 0x4935b0 (operand/parenthesis/double forms).
A failed /Yu experiment: PageCampaign under the PCH without the two references keeps NewPatrol in place and ??_G last.

## 2026-11-10 third sweep (non-PageBarracks Pages/Menu/SH3, caller)
* PageInterior Message 0x4749a0 MATCH: the 0xaaaa1005 cases `break` to one `return 1` after the inner switch, with
  `default: ReleaseScreen();` (was `return 1` per case; codegen-recipes item 49's "one return per handler"). The shared
  SetupScreen tail then loads ecx before the `push eax`, as in sh3.exe. Same behaviour. TU 18/18.
* PageInterior passes the emission-order test (new /Yu user, SH3/build.json; `#include "StdAfx.h"  ` prefixed to line 1):
  * ReleaseScreen is declared in the class and defined `inline` on the line after its annotation (0x474760, between OnClose and
    SetupScreen): as an in-class body its out-of-line copy came first in the object.
  * OnDrag reads `g_MenuInput.IsDragging()` (the menuruntime.h accessor PageExterior's OnDrag uses; evidence there).
  * FITTED (ordering only, code unchanged): late inlines defined at the end of the file, `MapViewAt(i)` (SetupScreens,
    ResetAlpha), `IsPickable(u)` (PickUnit, OnRightClick), `GunActive(g)` (UpdateGunInfo). With them every function after
    Message is in the end phase behind `??_GCPageInterior`, as in sh3.exe (cl-emission-order.md "??_G and late callees").
* Dead ends (do not repeat):
  * Title-bar ResetAlpha family (0x451f90 measured): the block as an inline helper (`inline`: not inlined under /Ob1, 97 B;
    `__forceinline`: identical to the written-out code, 224), a TitleWidth/TextW helper, the width as one expression (229),
    w2/wi locals, negation, float w1, a `ws[2]` array: 224-249. **Lead:** re-reading `t = ForeTitle(game);` (was PageItem108) between the two
    GetTextWidth calls removes the zero cache from ebp (224 -> 59; w1 then sits in ebx, `this` in edi). So the zero in ebp
    is tied to t's live range across the first call, not to the number of zero references. The original keeps t in edi
    across that call and spills w1; no source form found yet.
  * PageSingleMission ResetAlpha 0x454c60 (6, `pop edi` before the m_desc store): chained/swapped bool stores, `*m_desc`,
    a `char* d`, `strcpy(m_desc, "")`, a game-title local, `fmt` declared apart or assigned in the sprintf argument, `= 0`: flat.
  * Menu CreateMenuButtonRow 0x496f30 (5): assignment inside the MoveTo expression, `MenuItem* b`, a reference, a pointer,
    float/double x locals: flat.
  * SH3 Timer ctor 0x4024c0 (8): zero loops over m_total (QuadPart, parts), `Reset()` call, freq local: flat (memset first 89).
  * Menu SoundSM order (fullcheck): an in-class `virtual ~CUboatStateAction() {}` (??_G goes to the class, 15/16) and an
    out-of-class `inline` ctor before the register ctor or at the top: no change. The original's `??4CEarthCoords` before the
    register ctor and `??_G` after it are not reproduced.

## 2026-11-10 fourth sweep (non-PageBarracks Pages, caller)
* **Title-bar ResetAlpha family solved** (codegen-recipes item 53). The two GetTextWidth calls are one expression with the
  font read at each call: `float w = (float)(((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text, 1.0f) -
  ((MenuFontMetrics*)t->m_font)->GetTextWidth(t->m_text + 1, 1.0f));` (two lines; no `w1` local). cl evaluates the right
  call first, and its result is an expression temp that is spilled across the second call (sh3.exe's `mov [esp+x],eax`),
  while `t` stays in edi across the first call. With a `w1` local the value took ebp and 0 was cached in the paid-for ebp
  (224); with the inline `FontOf(t)` both font loads were hoisted above the first call (229). New MATCHes: PageSettingsMenu
  0x451f90, PageSelMission 0x472c10, PageMain 0x44bdc0, PageSettings 0x453940, PageCareerNew 0x450de0, PageFore ResetAlpha
  0x456670, PageVideosettings 0x472190 (SHOW_GAME_TITLE in PagesE_ext.h), PageSetPlayerName 0x453150 (the `#if 0` draft
  compiled, 7/7).
* Where sh3.exe caches 0 in the register that `t` takes later (SetPlayerName ebp, Videosettings ebx), the
  `*(int*)(game + 0x10c) = 0;` store comes before `MenuItem* t = *gameTitle;` (the zero's range ends before t's); in the
  five others t is read first, as before.
* PageFore Message 0x456790 214 -> 146 with the same one-expression form (still STUB: sh3.exe reloads m_title and m_scroll
  for the first width call).
* **fullcheck 50 -> 57 from the pages**: PageSettingsMenu, PageSelMission, PageMain, PageSettings, PageCareerNew,
  PageVideosettings became /Yu users (SH3/build.json, `#include "StdAfx.h"  ` prefixed to line 1); PageSetPlayerName (a user
  already) now spans its range. The functions sh3.exe emits after `??_G` use a PCH inline (FITTED where the original's own
  inline use is unknown): `FindGameObjectL` (PagesL_ext.h) for the 0x62000000 lookup in every ResetAlpha (SHOW_GAME_TITLE
  too), `MenuStr(id)` for one GetString in CareerNew Message, Main ResetAlpha, Settings Message/Action, Videosettings
  Message/Action. PageSettings includes PagesE_ext.h instead of PagesD_ext.h (whose `<math.h>` after the PCH compiles the PCH
  operators first) and declares the four PagesD_ext.h names it uses on former blank lines. `FindGameObjectC` (PagesC_ext.h)
  is a plain `inline` now (its unreferenced static copy counted in the span, item 49). Videosettings' ordinal pin (Message
  0x471cd0) re-tuned for /Yu: window 1-2, 4-6, 36, 54..59, 61..63; 56 names.
* Dead ends (do not repeat): PageFore Message (a `t2` local, `*&m_title`, `MenuItem*& tr`, `++*&m_scroll`, `int& sc`, cast
  forms: 142-172).

## 2026-11-10 fifth sweep (helpers hA5, hB5)
* PageLayout CPageLayout ctor 0x47b710 **MATCH** (hB5; 362 -> 0; PageLayout 32 -> 33/36): `memset(m_148[i], 0,
  sizeof(m_148[i]));` before `m_160[i] = 0;` in the loop (sh3.exe re-does `xor edi,edi` each pass with a `mov ebp,eax`
  destination copy: item 17) and `m_178 = m_17c = -1;` (sh3.exe stores +0x17c first: item 18). Same line count.
* PageCareerMain UpdateBase 0x44fce0 (319, unchanged; hB5): logic matches; sh3.exe loads the career chain a second time
  for `f`, keeps f in ebx and hoists nbDate. Dead ends: typed chains everywhere / mixed with CareerC(), an inline
  CurFlot(CCareer*), an `int nb` local: identical code.
* PageFore Message 0x456790 (146, unchanged; hA5): sh3.exe reloads m_title into edi and reads m_scroll from memory at the
  else block, and loads the font before each GetTextWidth (9 bytes longer than ours). Dead ends at 146: ForeText inline
  helpers, `m_title->m_text + m_scroll` direct, no `t` local, a `len` local, raw offset casts, a `self` copy,
  `++m_scroll; int n = m_scroll;`. Worse: dead `y = 0.0f` (105, still CSE'd), swapped arms (148), explicit strlen loop
  (216), nested ifs/goto (342), inline helper for the else block (245, not inlined), `__forceinline` (153).

## 2026-11-10 sixth sweep (helper hB6)
PageCareerMain.cpp 9/12 -> **12/12** (sh3recheck: 0 losses; no out-of-order note from sh3match). No logic changes (the
three functions already behaved as sh3.exe; only the source forms changed). Line count unchanged (458).
* UpdateSubType 0x44ed30 MATCH (248 -> 0): `int year = career->m_yearIdx + 1939;` before the loop. sh3.exe computes the
  compared year in the entry block with its own career load (B), separate from the loop guard's (A): a loop-invariant
  written in the body is hoisted by LICM *after* the guard and CSE'd with nothing, the named local before the loop is not.
* UpdateBase 0x44fce0 MATCH (319 -> 0): no `SFlotilla* f` local (hB5's lead "the original reloads the career for f" was
  this): `CareerC()->m_flotillas[flot].m_nbDate` / `.m_nPeriods` in the loop conditions. The rotated loop's guard gets its
  own career chain (sh3.exe's second load, kept as the flotilla pointer in ebx and reused for nPeriods); the `f` local
  was CSE'd with the flot statement's career instead. Plus the k-loop form below.
* UpdateFlotillas 0x44f700 MATCH (1289 -> 0), three changes:
  * the period test is two locals, `int s = (date0[k]*100 + month0[k])*100 + 1; int e = (endYear[k]*100 + endMonth[k])*100
    + 31; if (s <= date && date <= e)`, all through the career chain (no `SFlotilla* fl`). cl sinks both into the
    branches, but `e`'s career base is then the preheader's hoisted career (sh3.exe's spill at [esp+0x3c]); with the end
    bound written in the `&&` the end part re-reads g_pGame->m_sim->m_career each iteration. Same lever in UpdateBase.
    With it the register ranks also come out as in sh3.exe (this in edi, -1 esi, 0 ebx, the flotilla offset in ebp,
    `push ebp` shrink-wrapped into the loop guard).
  * `PlaceFlotilla(career->m_flotList[n++], &ini, k);`: cl sinks the increment of the local past the call (sh3.exe loads
    n after the call); `n++;` as a statement after the call rotates eax/ecx/edx in the argument and post-call blocks
    (1 byte short). `int& id`, `[*&n]`, `++n`, `n += 1`, a CIniFile* local, CareerC() spellings: no change.
  * `m_2a8->SetText(MenuStr(..))`, `m_2ac->SetText(MenuStr(..))` (menuruntime.h inline): the id is evaluated before the
    MenuItem pointer as in sh3.exe (codegen-recipes item 54). Both needed.
* Dead ends (do not repeat): UpdateFlotillas calibration showed +1 `this` and +1 zero reference flip the register ranks,
  but every natural zero tried (dead `int i = 0`, `int k = 0` / `int date = 0` / `int f, d` at the top, `n` at the top)
  either changed nothing (dead inits are dropped before counting) or moved n's store; the s/e locals fix it instead.
  CareerC() vs `g_pGame->m_sim->m_career` spellings are identical IL here (UpdateBase/UpdateFlotillas, all combinations).
  UpdateBase: `SFlotilla*`/`SFlotilla&` locals, an inline FlotCM(i), `CareerC()->m_flotillas + flot`, CurFlot helpers with
  or without parameter, a `sel` local: all identical (f is always folded into the first career load). Ordinal sweep 0..60
  after the pin (line 4): flat for UpdateFlotillas.

## 2026-11-10 seventh sweep (caller)
* **PageGame Action 0x44c460 written from sh3.exe, MATCH** (1011 bytes; PageGame 16/17 -> 17/18). It was missing from
  Ghidra's function list and from every TU (found by a scan of 16-aligned starts after int3 padding that no annotation
  claims). Per frame while shown: GetTimeComprManager()->vf11(); in a multiplayer game a lost/unjoined connection stops the
  time and, once (m_10f), shows the "" / string 0xc16 prompt and posts command 0x1c; the start barrier (Set(2) once, then
  wait for IsSet(2) with the master's Action(0) and Sleep(5)); the report-flags pointer m_110 from library 0x2ab52f64; the
  messenger's vf05 before and after; g_bSceneDirty; while the time runs: ClearNewContacts, the simulation's Action(dt),
  g_pSubWeapon->Update / g_pGuiDials->Action with the compressed dt, UpdateClosest; patrol state >= 0x4d posts 0x1b
  (single player) or 0x1c once (m_10c; that path skips the final messenger call, as in sh3.exe). The master's Action(0)
  goes through a `sRefTarget* mp` local (2 bytes otherwise).
* **PageAcademy Action 0x46deb0 MATCH** (8/10): the two focus tests are a loop of two over the adjacent m_mission/m_video
  members (codegen-recipes item 62).
* **PageCareer UpdateButtons 0x44dc50 96 -> 69**: the zero stores written in each branch, so 0 is cached in edx as in
  sh3.exe; left: sh3.exe stores m_column (eax, known 1) to the first button.
* **vftable_check.py: 0 wrong slots in every page of this scope.** The overrides whose bodies ICF folded into another page's
  copy are written with that body (declaration on the dtor line, definition at the end of the .cpp): PageGuiReplay Action
  (= CPageFore::Action 0x476980) and Draw (= CPageTDC::Draw 0x47fab0); Refresh = CPageSettingsMenu::Refresh 0x451f30 in
  NavalAcademy, SelMission, UboatUpgr, Videosettings; = CPageCareerHist::Refresh 0x48f060 in Academy, IngameOptions;
  = CPageGuiEventCamera::Refresh 0x47ae50 in EventCamera; Draw = CPageTDC::Draw in AudioSettings, Shell; Action =
  CPageNetLogin::Action 0x486a30 in Credits; PageEffects Draw = the shared `ret 4` 0x516bd0. Match counts unchanged.
* Measured, no gain: PageEffects OnEvent (item 57's null-test forms: 17), Timer ctor (redundant casts, a frequency local:
  8), Game Activate (if/else, nested returns: 12), RecognitionManual Draw (memcpy/loop/pointer copies of the tint: 162),
  NavigationMap UpdateTips (reference/pointer element locals: worse).

## 2026-11-10 eighth sweep (caller + helpers hA8/hB8)
* **PagePatrolHist 8/8 and fullcheck OK** (fullcheck 65 -> 66). hA8 matched ShowPatrol 0x462500 (re-read `m_medals[k]` in each
  test and in the MenuStr argument, no copy locals; TU_MAP_453000-465a00.md). The caller made the TU a /Yu user: SH3/build.json
  "pch" users + `#include "StdAfx.h"  ` prefixed to line 1; PagesE_ext.h instead of PagesD_ext.h (whose `<math.h>` after the
  PCH compiles the PCH operators first), `extern int g_startYear, g_startMonth, g_startDay;` on the former blank line 5;
  FillPatrolList's format string through `MenuStr(0x5f)` (FITTED: the PCH inline that defers it). Object order now ctor,
  SaveScrollOrigin, Refresh, `??_G`, ShowPatrol, Message, FillPatrolList, ResetAlpha, as in sh3.exe. Code unchanged (8/8).
* PageUboat Message, PageTorpedo Message, SetupBoat (hA8) and PageLoadCareer Message/FillList/UpdateInfo, Game LoadMenus (hB8):
  logic re-verified against sh3.exe block by block, no errors, no kept change; dead ends in the per-range maps and SH3/TU_MAP.md.
  (Line 334 of this map still says ShowPatrol "68%": superseded.)
* Measured, not kept: PageCareer UpdateButtons 0x44dc50 (69): sh3.exe stores m_column's register (known 1) to m_28c; `= m_column`
  is folded to the immediate (69), a state local or nested forms merge the arms (45, shorter than sh3.exe).

## 2026-11-11 ninth sweep (caller; helpers hA9/hB9 in Mission/game/Sensors and Menu/menubase)
* **MenuUtils DrawDial 0x4473e0 MATCH** (49 -> 0, 1163 bytes; MenuUtils 32 -> 33/33). The frame map showed sh3.exe's r, g, b
  in three adjacent ascending slots (0xc/0x10/0x14) where ours had three scalars spread by reference count: they are one
  array, `float rgb[3]` (49 -> 11). The rest: no `hdu` local; `du * 0.5f` is written in each vertex initializer (cl CSEs
  it after the first vertex's `y - m_h`, as in sh3.exe; the named local was computed ahead of it). codegen-recipes item 68.
* **PageRecognitionManual DrawScale 0x479bc0 MATCH** (426 -> 0, 738 bytes; 18 -> 19/20). Both loops' guard and bottom
  test load their operands in opposite orders in sh3.exe (guard `x + 2 < right`, bottom `px > x + 2`; label loop guard
  `lim <= right` with lim kept on the x87 stack, bottom `p >= lim`), which no for/while spelling gives: FITTED
  `if (x + 2.0f < px) do {..} while (px > x + 2.0f);` and `float p = right; if (lim <= p) do {..} while ((p -= seg) >= lim);`
  (the label loop's own `p` puts it in y's dead slot, item 64). Same behaviour (the same predicates, NaN included).
  Note from sh3match: 0x479490 and 0x479bc0 are emitted before a lower-addressed function (TU not complete: Draw 0x47a6e0).
* **PageNetFinal / PageNetGameSettings vftable slot 9** (coordinator task): `Action` overrides with the ICF-folded bodies
  (0x486a30 = `MenuPage::Action(dt);`, 0x476980 = `if (m_state == 1) MenuPage::Action(dt);`), declaration appended to
  the dtor line, definition at the end of the .cpp. vftable_check: 2 -> 0 wrong slots; sh3recheck both TUs: 0 losses.
* Measured, no change (do not repeat):
  * PageShell Action 0x4119a0 (15): `*&j`, `int& jr = j` (1722, j becomes address-taken), a const reference,
    `for (int i/j ..)` (no split homes: frame_map shows every object at the original's slot), `int k`/`n, rem` at the top,
    rem first (705), `n += 1`, `(k == n - 1 && rem != 0) ? rem : max` (16), `slot++` as a statement, inline helpers
    for the slot (811) or the icon (807), a `kind[i]` copy in the k body. The store order follows from j's register
    (eax ours, edx sh3.exe): with j in eax the m_04 store must precede the reload of n into eax.
  * PageFinal ResetAlpha 0x455f60 (828): the extra bytes are loop padding, which follows from one byte of code size
    earlier (`mov ecx,[g_pGame]` 6 bytes vs `mov eax,[g_pGame]` 5) in the career branch's register rotation that starts at
    `titles[s - 0x4e]` (sh3.exe loads it into eax, s's register); `const int& sr`, `int t`, MenuStr, a string local (823),
    no s local, a 0-based index (842), the m_1da35c store moved (476, worse).
  * PageUboat Message 0x4602e0 (2760): the three `m_c04->SetText(GetString(..))` sites (ShowCampaign inlined twice, case
    4): sh3.exe loads the vptr before the GetString call and re-reads m_c04 for `this` after it; ours spills the adjusted
    pointer. A probe with the real headers (MenuScrollText* member, CMenuStrings::GetString) gives sh3.exe's reload in an
    isolated function, so the form is right and the spill is a register-pressure decision of this function (as the `sel`
    reload after AddItem). `((MenuText*)m_c04)->` (2424, size +8: keeps the adjusted pointer in a register), a string
    local (2750), `(MenuItem*)`, MenuStr: no.
  * PageTorpedo/PageShell LoadLayout 0x40bba0/0x4109f0 (1111): `if (k) f(..); else f(..);` arms on section uses (item 63:
    1132-1133), a dead `section[0] = 0` (1176), m_guns spellings `*(..m_guns + k)`, `(&m_guns[0])[k]`, operands swapped,
    `(m_8f4 + 1)[k]`, a 1-based k: identical code (the association `(career + esi) + tv` is the strength-reduced IV
    shared with `m_8f4[k + 1]`).
  * PageUboatAces FillList 0x465130 (48): the unrolled patrol sum's reassociation order changes with the loop's IL
    (`for (int j` 56) but not with ordinals (0..63 typedef sweeps at line 1 and in the function: flat); `< last + 1`,
    reference/explicit accumulator forms, a cast, while/++j, statement order: no gain.
  * PageLoadCareer FillList 0x4693e0: the frame map shows a permutation of ~30 scalars and temps (section 4 bytes lower in
    sh3.exe); not attempted further. CareerUtils CountRatingGrades 0x440290: guarded do/while forms give identical code.

## 2026-11-11 tenth sweep (caller; helpers hA10 in Mission, hB10 in Menu/menubase)
* **CareerUtils IsPlayerHullAboveWater 0x43deb0 is `bool`** (CareerUtils.cpp/.h; still MATCH, `return a + b > 0.1f;`): every
  caller tests `al`. With it and a per-arm ShowGamePage call, Game HandleEscape 0x404480 MATCHes (SH3/TU_MAP.md). The
  PageBarracks / PageSaveInGame `((bool (*)())IsPlayerHullAboveWater)()` casts and PageFinal's local bool declaration are now
  consistent with the definition (code unchanged).
* **CareerUtils UpdateCareerStatus 0x4412d0 563 -> 162** (STUB): the two double copies m_170/m_178 are a loop of two over
  the adjacent members (`for (int k = 0; k < 2; k++) (&rec.m_170)[k] = (&GIC()->m_1d9e50)[k];`, FITTED): sh3.exe 0x4413a7
  indexes them `imul eax, cur, 0xba` / `fstp [edx+eax*8+0x170]` (item 66's scaled index, here qword). Left: sh3.exe stores
  `fmt` (GetString(0x2e)) right after the call; ours keeps it in eax across the g_pGame reload (swapped statements, a
  `ls` local, a desc pointer, a double heading: no gain). Note: Ghidra has a bogus start at 0x441439 (mid-instruction), so
  frame_map cuts the original at 361 bytes; sh3match's byte count covers the whole function.
* Measured, not kept (do not repeat):
  * ArrangeCrewForSide 0x4448b0 (599): the nine `.last = QUOTAZ(side, k, 1) + c` statements are an unrolled loop in sh3.exe
    (`int f[9] = {13, 28, ..}; for (k < 9) last = g_CrewQuota[side].cat[k].count + f[k]; for (k < 9) first = f[k];` gives
    sh3.exe's first block byte for byte, the `side*12` / `[eax*8+sym]` form). But that completed `for` also makes cl inline
    MapRankIndexI in the swap loop (item 12's rule) and then unroll the 12-iteration swap loop (1875 bytes). sh3.exe inlines
    it without unrolling, with the table stores inside the loop before the id test. Not unrolled only with contrived loops
    (`while (i < 12) { int k = i++; ..}`: 995 bytes = sh3.exe's size, 650; with the table as a loop-body array: 979/542, but
    cl then hoists the table stores out of the loop). Every for/while/goto/forceinline form tried: listed in the scratch
    variants; no natural form found.
  * MarkPromotions 0x43ea60 (270): writes through a `SCrewRec* crew = g_crew` alias (item 13) to make cl reload the globals
    in the second loop: 270-292, no gain.
  * PageEventCamera Draw 0x44d8d0 (429): the saved camera parameters sit in sh3.exe's slots zNear -0x154, y0 -0x14c, x1
    -0x148, x0 -0x144, y1 -0x140, zFar -0x13c, e4 -0x138 (not an array order); objs[] right below text. Not attempted.
  * PageLoadCareer FillList: `i` maps to three sh3.exe slots in the tail block, but the whole tail frame is permuted (3 of 35
    aligned accesses at the original offset); not attempted.
  * Ternary call arguments rewritten per arm: PageTorpedo Action UpdateGroupSlot (1547 bytes, shorter than sh3.exe's
    1607: wrong), PageFinal ResetAlpha MoveTo (loop of two, folded constants: not applicable).
* **Network pages / emission order (measured, nothing applied).** Probes (scratch, cl 13.10 /O2): a class template's
  members and a non-template class's in-class members used only by a static object's dynamic initializer both get
  compiled at the TU end, after every in-place source function; a template base gives the same. So sh3.exe's
  "TObjectCreator members before source functions" (SaveMsgs, GameInfoSensor, NetSync's leaf block after Clear,
  NetSession after CListBinder's ctor) means: every source function after that point is an end-phase function, i.e. the
  /Yu PCH-inline pattern, not an early creator. NetSettings' callee-after-caller (CNetText::Serialize 0x4093c0 calls
  ReadInt 0x409430 / SerializeBytes 0x409490 by direct `call rel32`, both emitted after it) is outside the model: a TU-defined
  direct callee always precedes an in-place caller, unless a DFS back edge drops the edge (would need a callee -> Serialize
  reference); still open.

## 2026-11-11 eleventh sweep (caller; helpers hA11 in Mission, hB11 in Menu/menubase)
* **frame_map and Ghidra's bogus start 0x441439** (mid-instruction inside UpdateCareerStatus 0x4412d0): frame_map.py takes the
  original's end from sh3match.known_function_starts, so it cut the original at 361 bytes. Work-around without editing either
  tool: a wrapper that drops the bogus start from the cached start set before calling frame_map.main (scratch
  build/sw11/me/fm.py: `s = sh3match.known_function_starts('sh3exe', img); s.difference_update({0x441439}); frame_map.main(argv)`).
  With it the map covers all 774 bytes: 5 of 6 aligned accesses at the original offset, no split homes. Lasting fix (not done,
  owner's call): an exclusion list next to tools/data/extra_starts read by known_function_starts.
* **UpdateCareerStatus 0x4412d0 (162, unchanged).** The code is identical up to +0x239: after the `port` if/else join sh3.exe
  starts the GIC() chain in eax (`mov eax,[g_pGame]; mov ecx,[eax+0xd8]; mov eax,[ecx+0x83c]`), ours in ecx/edx; after
  GetString(0x2e) sh3.exe stores `fmt` at once and reloads g_pGame into eax, ours keeps fmt in eax. Measured, identical or worse:
  heading as a ternary / double ternary, fmt or loc or all locals declared at function top (identical), fmt/loc order swapped
  (72), no fmt local (108), no loc local (68), a `where` local for GetString(loc) (65), loc before heading/port (86/98), an inline
  accessor instead of the GIC() macro for the tail statements (identical), `&g_BoatNames[..][6]`, `(char*)` casts.
* PageMissionOrder DrawOrders 0x476a80 (2, unchanged): first-row cast forms (no cast, operand swaps, `(int)` inner), `int done;`
  then assignment, an inline MenuStr / own `s0` for the first string: identical code (the header row's temp keeps the later
  temps' slot).
* MenuMovie CMenuAnimScroll::Draw 0x44aba0 (262): `(float)rem` / `(float)(color & 0xff)` at each use instead of offset/alpha
  (item 70's lever): 262 / 239 bytes but 3 bytes over the original size: not kept.
* **Network pages as /Yu users (task: the creators-first pattern), measured, nothing kept.** Pages PCH user + `#include
  "StdAfx.h"` prefix on line 1: PageNetSync order breaks 9 -> 8 (adjacent descents; GetObjectType/`??_G` of CPNSTextMessage
  move to the top, SaveScrollOrigin..RemoveLine stay in place and would each need a PCH inline); PageNetSession 9 -> 10 (worse).
  The creators' GetCreator-before-GetName order would need MSGNET_CREATOR_GETCREATOR_FIRST inside the shared Pages PCH (all
  users' creator pairs), not tried. Import counts not checked (nothing kept). SaveMsgs: Menu/TU_MAP.md "eleventh sweep".
* **Link-agent source tasks (caller, eleventh sweep):** PageCredits.cpp line 9 defines `char g_CreditLines[400][0x80];` (.bss 51,200), PageInterior.cpp line 6 `Quat g_White = {1,1,1,1};` (.data 16, 4 x 0x3f800000 at 0x53cbc0), MenuUtils.cpp line 13 `sMaterial g_MarkerMaterial(0xfffffffe, 0, 0, 0, 0, 0, NULL, NULL);` (its `_$E1`/`_$E2` byte-identical to 0x51b270/0x51c890; .bss 168 = 0x5471c0..0x547268). All three MATCH sets unchanged, fullcheck OK. CameraCmd needs no source change: 0x532504-0x5328ec are VoiceCmd s_voicePhrases literals (sh3commands).

## 2026-11-11 thirteenth sweep (caller; helpers hA13 in sh3commands/Game/Timer, hB13 in PageUboat/PageTorpedo/PageShell)
* **PageSingleMission ResetAlpha 0x454c60 MATCH** (6 -> 0, 189 bytes; TU 9 -> 10/10): `s_bFirst` / `s_bLoaded` have external
  linkage (FITTED; nothing else references them, .bss 0x5472e8/0x5472e9 unchanged). As TU-statics cl knew their stores could not
  alias `this`, and scheduled `pop edi` above the `m_desc[0] = 0` store; sh3.exe keeps the member store first (codegen-recipes
  item 51's lever, here on an epilogue pop). Same behaviour.
* **PageRecognitionManual Draw 0x47a6e0 MATCH** (162 -> 0, 256 bytes; TU 19 -> 20/20): ColorToQuat's tint argument is read
  through `g_MenuFocus_p3` (the spelling of the restore after MenuGroup::Draw), not through the `focus` copy: sh3.exe forms
  `lea edx,[ecx+0x58]` again for the push, ours had CSE'd it with the struct copy's source address. cl still CSEs the global
  load with `focus` (no store in between), so only the address is a new expression. Same behaviour. (TU emission order still has
  0x479490/0x479bc0 out of order.)
* **PageSaveInGame Message 0x470310 MATCH** (276 -> 0, 1452 bytes; 18 -> 19): case 3's replay arm ends with its own
  `m_12c->m_state = 0; break;` (sh3.exe keeps that copy of the tail; codegen-recipes item 79).
* **PageAcademy Message 0x46e650 MATCH** (487 -> 0, 1458 bytes; 8 -> 9). **Logic fix:** ShellExecuteA's nShowCmd is
  SW_SHOWDEFAULT (sh3.exe 0x46eab0 `push 0xa`; ours passed SW_SHOWMAXIMIZED). Then the 0x19000009 case writes `m_108 - 1` at each
  use (no `last` local: sh3.exe's `lea ecx,[eax-1]`). StartExam 0x46df70 (592): `return CheckCareerStart() != 0;` compiles to
  neg/sbb where sh3.exe has `test al,al / setne al`; plain/ternary/`== true`/casts measured, none gives it; plus the item-72 lea tie.
* PageTDC LoadSalvos 0x47fce0 47 -> 24: a `char* name = ((char**)plat)[4];` local on the path line (FITTED) loads the
  platform name between the path and key zeroing as sh3.exe does; left: name in eax / key zero in ecx (sh3.exe: ecx / eax) and the
  `xor` / `path[0]` order. Flat over a 0..63 ordinal sweep, `const`, `= {0}` forms, a reference, declaration orders (A1..A6).
* PageAudioSettings Message 0x454050 463 -> 416: BUTTON_CHECKED is `if (id - 0x6d000022 == 0)` (sh3.exe's `lea edx,[ebp-..] /
  test edx,edx`; the WORKER_RULES idiom), on the same lines. Left: the BUTTON_RELEASED block order (sh3.exe: the back case falls
  through from the dispatcher and the apply case jumps into it); fall-through order and a duplicated back tail (not merged: 916
  bytes) do not give it.
* Measured, not kept (do not repeat):
  * PageCaptainLog ResetAlpha 0x475ff0 (257): sh3.exe caches 0 in edi (`cmp ecx,edi` for the m_pageGame test, `push edi`,
    the three state stores). Calibration: one more zero store anywhere in the stores block (e.g. `m_128->m_state = 0;` in the
    mission-log branch) gives the original prefix exactly up to +0x175 (257 -> 109). Code-neutral forms tried: item 63's
    `if (c) S; else S;` on each of the three stores with conditions on count/m_text/m_shownPage/m_page (the arms get different
    registers and are not merged: 94-122), the duplicated SendGameMessage call (not merged), per-branch zero stores (378). Open.
  * PageLayout FitCrewBar 0x47b1c0 (271): sh3.exe keeps g_pGame in ecx across the loop's back edge, the sum in ecx and n in eax
    (two variables), forms Prev()'s member address (`add eax,0x27f0` as OnScrollButton's `int* cur`), and its back edge re-tests
    `n < maxCount` (not threaded). Tried: the pointer form of Prev (307), an `s` local, `while (cur > 0 && n < max)` in both
    orders (282-305): no gain.
  * PageLayout OpenCrewMenu 0x47db50 (292): sh3.exe pushes edi only after the m_5bc/modal `return false`; nested `if (cat != 4)
    / if (!above)` forms are code-identical, early returns for the outer tests are worse (320).
  * PageMuseum LoadDescription 0x4676c0 (313, 100 bytes short): sh3.exe calls strcmpi once (one GetDisplayName/strcmpi tail at
    0x467819) but keeps three copies of `cls = ListItem(..)` plus the item load (case 0's second arm and case 2 merged, case 0's
    first arm and case 1 byte-identical but separate); ours merges all arms into one. A per-arm `it` local (460) and per-arm
    strcmpi with goto (705, nothing merged) do not reproduce it.
  * PageNavigationMap UpdateTips 0x473cf0 (112): sh3.exe forms `lea ecx,[esi+edx]` (&m_tips[i]) after GetAbsPos and copies the
    element once more (`mov eax,edx`) before the ID read; element/pointer/reference locals and inline TipHit helpers (by value,
    by reference, by pointer) are worse (153-219). Draw 0x4739b0 (181): the constant 1 is cached in ebx (sh3.exe: overlay in
    ebx); overlay-local forms and if/else splits: no gain.
  * PageEffects OnEvent 0x46c160 (17): `push esi` before the m_44 test in sh3.exe; null-test chains through a local, a ternary,
    `e = 0` first, an initialised `e`, a `#define` for ev: identical.
  * PageMissionOrder DrawOrders 0x476a80 (2): frame_map shows only the first row's int->float temp in done's slot (0x14 in
    sh3.exe, 0x10 ours); a second `done2` variable and a function-top `int done;` are identical.
  * PageCareer UpdateButtons 0x44dc50 (69): sh3.exe's first store uses eax (known 1) because its first pointer went to edx;
    `= m_column`, a local/reference copy, `!= 0`: identical; `< 2` is shorter (60, wrong test).
  * PageCareerMenu Action 0x451a00 (233, only one instruction differs): sh3.exe loads g_startMonth into edx for the first
    `m_month != g_startMonth` test; operand swaps, a negated condition, a local copy: identical.
* Recipe items 80-83 applied (caller, after the research agent's notes):
  * PageTorpedo Action 0x40de40 960 -> 950: the room-config lookup is the plain `for (i = 0; i < 12; i++)` index loop again, kept
    rolled by a FITTED folded pin `TorpFoldPin(false)` (item 80; `__forceinline`, not static); the lookup block is now sh3.exe's
    instruction for instruction (pointer IV 0x566a74 .. 0x56e6c4). Left: the inlined UpdateGroupSlot argument order.
  * CareerUtils ArrangeCrewForSide 0x4448b0 (599): the pin rolls every loop of the function, also the nine `.last` statements
    written as a loop (685); the pin alone changes nothing (599). Not kept.
  * Item 82 zero-trip pins (1..4 at the function top): PageTorpedo LoadLayout 0x40bba0 (442, an IV association, not a lea tie)
    and PageAcademy StartExam 0x46df70 (592): flat.
* Helpers hA13/hB13 (their run was cut off by the session restart; changes verified here by sh3recheck, 0 losses): Game.cpp
  AttachToSlots 0x403020 MATCH (logic fixes noted at the source lines: slot i - 1 for the 9/10 cases, no return after slot 9,
  no `i < 9` test on the else path), SetupSlot 356 -> 333; KeyCmd 12/12 (Update 0x516510 MATCH: a `keys` local and KeyCmd.h's
  match test as `if (!(..)) return true;`, FITTED); AI_SM_Actions PopOrder 417 -> 104, PeekOrder 402 -> 280; PageUboat 64 -> 67
  (LoadGunPicture 0x459410 item 63 arms, DrawSlots 0x459cd0, LoadEquipPictures 0x45d8b0), PickBoatName 307 -> 12; PageShell /
  PageTorpedo LoadLayout 1113/1111 -> 442 (`char section[11]`, item 74).

## 2026-11-11 fourteenth sweep (caller)
* **PageSingleMission (10/10) and PageSaveInGame (19/19) are /Yu users** (SH3/build.json "pch" users + `#include "StdAfx.h"  `
  prefixed to line 1). Under the PCH `??_G` waits for the PCH operator delete, and the functions sh3.exe emits after `??_G`
  each use a PCH inline (FITTED, same code): SingleMission LoadMission reads the list items through PagesL_ext.h's
  `CListBoxH::ItemAt` (the TU-local ListItemSM helper is gone; Draw follows through LoadMission), ResetAlpha uses
  FindGameObjectL; PagesE_ext.h instead of PagesD_ext.h (its `<math.h>` after the PCH compiles the operators first), with
  `extern int g_startYear, g_gameMode;` on a former blank line. `s_bFirst`/`s_bLoaded` are `= false` (FITTED: under /Yu the
  uninitialised .bss hash walk put s_bLoaded first; the explicit-zero group keeps definition order, 0x5472e8/0x5472e9).
  SaveInGame FindSave uses `ItemAt`, AddName/ShowSaveResult/ShowDeleteResult `MenuStr` (LoadCrew follows through FindSave).
  Both objects: emission order = address order, import references unchanged (17/17 each).
* **PageRecognitionManual order (measured, open):** our `??_G` is compiled right after the ctor (sh3.exe: after PrevUnit) and
  DrawScale is end-phase because of its function-local `static sMaterial` (guard 0x553f10, atexit thunk 0x51c8d0): the same
  open case as PeriscopeView DrawScale (Menu TU map, tenth sweep). A /Yu build would defer `??_G` to the head of the end
  phase, still ahead of DrawScale; not changed.
* **Item 81 checked on the large Messages (calls.py-style call lists, sh3.exe vs ours):** PageUboat Message (172 calls),
  PageTorpedo Message (100), PageLoadCareer Message (185) / FillList (99), Game LoadMenus (173): every site inlines/calls the
  same callee as sh3.exe; the differences are which import is register-cached (LoadCareer Message: sh3.exe caches
  CIniFile::SetPrivateProfileInt in ebx at three sites, FillList calls sprintf directly where ours caches it in ebx). Item 81
  is not their lever.
* PickBoatName 0x45c7f0 (12): sh3.exe keeps i in eax on the skip path (the reload sits in the body's tail, the m_count store
  after it); statement orders, `++`/`= +1`, `m_names.` spellings, other arm conditions, a `continue` form: no gain.
* MenuProgressBar Draw 0x44a2b0: sh3.exe has five MakeQuad calls with four shared DrawPrimitive tails, ours four (one grey quad
  call merged); `(float)` around the y2 argument or `a` (item 83) does not separate them. FillGunLists 0x45ccc0: sh3.exe keeps
  case 1's EngAlloc apart (register difference in the career chain, item 83's integer rule). FillFlotillas 0x466080: sh3.exe
  places the exit(0) and `m_ids[i] == -1` blocks after the `ret`; if/else order swaps and re-test forms: no gain.

## 2026-11-11 fifteenth sweep (hB15)

PageLoadCareer FillList / Message, codegen-recipes item 88's calibrations turned into source (probe `build/rg2/rp.py`, specs
in `E:\SH3\build\hB15\specs`).
* **FillList 0x4693e0: 2917 -> 2754 byte diffs (similarity 0.254 -> 0.291), still STUB.** Correction to item 88: the value
  sh3.exe keeps in ebx across the seven GetPrivateProfileInt calls is **realMonth**, not sReal (0x46952d `mov ebx,eax` after
  the RealMonth GetString; 0x4695cf `push ebx` is the realMonth argument, sReal comes from [esp+0x1c]). +2 realMonth dummies
  before the large sprintf: exact 403 -> 477 (sReal +2: 473). Kept, code-neutral (FITTED, item 63): `char* sPatrol; if
  ((int)realMonth < 0 || (int)realMonth > 0x7fff) sPatrol = GetString(0x6b9); else sPatrol = GetString(0x6b9);` on the
  sPatrol line (same line count). cl merges the arms and drops the test after allocation; the two condition references put
  realMonth in ebx, sprintf is then cached for the first two calls only, as in sh3.exe (exact 446, n 345 -> 308). The
  constants do not matter (`< 1`, `> 5 || < 3`, unsigned, `realMonth && ..`: identical). Same arms on sReal (realMonth
  conditions) merge too but give startMonth the ebx (437); on startMonth they are not merged (scratch lea registers differ
  per arm); one condition only (`if (realMonth)`) is not merged on sPatrol (dead realMonth load). Function-scope or loop-scope
  `realMonth` shared with the patrol-line block: no gain (396/403). `int n = i + 1`, a `line` pointer for m_curLines[i]: no
  change. Left versus the dummy form (477): the zero is no longer cached in ebx at the entry (xor ebx,ebx 0x46940a) and
  some frame slots; then the save loop (sh3.exe strength-reduces m_saveLines[i][j] into ebx) and CareerI() load scheduling.
* **Message 0x46a400: unchanged (3916).** In the delete-patrol arm sh3.exe has cur ebx, career ebp, sprintf edi, Destroy
  esi; ours cur esi (spilled), career edi, sprintf ebp. One `g_rc0 = cur;` at any of the 31 statement positions of the arm
  gives the same this/id/sprintf swap (exact 823 -> 379, n 399 -> 403): it is a function-level priority order, not a
  block-density effect inside the arm. Three dummies: exact 893 but n 476. Item-63 arms with cur conditions on
  `g_patrolsIni.Destroy()` / `g_careersIni.Destroy()` merge (size unchanged) but move only frame slots (sh3match 3916 ->
  3904); not kept (no register effect, a frame fit without a mechanism). On CreateIniData they are not merged.

## 2026-11-11 fifteenth sweep (caller)
* **PageTorpedo Action 0x40de40 950 -> 936:** the m_708 chain is `switch (m_708) { case 0: .. break; case 1: .. break; case 2: .. }`
  (sh3.exe 0x40e3a2 `sub edx,ebx / je / dec edx / je / dec edx / jne`; an if/else-if chain compiles to cmp/jne). Written on the old
  chain's lines (line count unchanged). codegen-recipes item 90.
* **SFlotilla (SH3/GameShared.h), coordinator task:** +8 is `m_nbDate` ("NbDate%d", the Date/Month/Starting count) and +0xc
  `m_nbStartingDate` (gameinfo Init 0x4f528f / 0x4f5266 / 0x4f5501). Names only: every user already read the original offset
  (CareerUtils 0x442a80 bounds the flotilla scan with `[eax+ebx+0x236360]` = record +8; PageCareerMain 0x44ed30 (+8) and
  0x44f700/0x44fce0 (+0xc) and PageUboat 0x457f90 (+8) are MATCH), so the uses were renamed with the fields; no logic change.
  (The pb-era note above that names `m_nbDate` in UpdateBase means the +0xc field, now `m_nbStartingDate`.) Full sh3recheck before and
  after: 0 losses.
* Measured, no lever: Game Activate 0x409330 (12 bytes: KillTimer's m_hWnd in eax after `push eax` in sh3.exe, ours ecx, and the
  later scratch registers rotate; locals, pins, StopTimer helper, branch forms identical), AttachSlotModel (item 88's arms give
  exact 189 but positional 840 -> 962: not kept), LoadMenus (two webs this / this+0x670 in sh3.exe; item 90).

## 2026-11-11 pin pass (counter_scope_search.py pinsweep, codegen-recipes item 94)
* **PageUboatAces FillList 0x465130 MATCH** (1639 bytes, 48 -> 0): top pins 59..104 except counts = 2 mod 4 (measured alone). Kept
  UA_FL_PINS (64; FITTED `#define` above the function, macro on the brace line; listed in re/archive/tools/data/pinned_matches/sh3exe.json).
  PageUboatAces 8/8.
* **PageAcademy StartExam 0x46df70 MATCH** (1756 bytes, 592 -> 0): top pins 24..27 aligned the whole function to 16 bytes; the end is
  `return CheckCareerStart() ? true : false;` (FITTED: sh3.exe `test al,al / setne al` 0x46e62c; `!= 0`, `!!`, casts and locals give
  `neg/sbb/neg`, a plain return none; same value), which leaves one `[ebx+edx]` operand order; 27 pins at the head of the equipment
  loop body (PA_SE_PINS, lines 183..191 all work, only 27) match. Listed in pinned_matches. PageAcademy 10/10.
* Screened, no MATCH (top/end/brace x 0..40, 44..120 step 4; lines mode where marked): PageUboat PickBoatName (lines), SetupBoat
  (+6 identical instructions at 72..80, lines), Message (+13 of 2041 at 72/76); PageTorpedo Message, PageLoadCareer Message (+12 at
  top 22), PageShell Action (lines), PageTDC LoadSalvos (lines), PageLayout FitCrewBar/OpenCrewMenu, PageEffects OnEvent, PageGame
  DrawPlayerName, PageMissionOrder DrawOrders, CareerUtils CountRatingGrades, MenuMovie CMenuAnimScroll::Draw, Game Activate /
  SetupSlot / LoadMenus, Timer ctor: one outcome or only worse.

## 2026-11-11 pq1 pass: emission order of PageUboatAces / PageAcademy (codegen-recipes item 95)
* **PageUboatAces and PageAcademy pass fullcheck** (73 OK). Both are /Yu users now (SH3/build.json "pch" users; `#include
  "StdAfx.h"` prefixed to line 1, no line moves); every function's code is byte-identical to before (copy compiles compared section
  by section, then sh3match 8/8 and 10/10).
  * UboatAces: sh3.exe has ctor, SaveScrollOrigin, Message, TakeBest, `??_G` 0x4650f0, FillList, ResetAlpha: the original
    order of a /Yu page whose last two functions use a PCH inline. PagesE_ext.h instead of PagesD_ext.h (its `<math.h>` after the
    PCH compiles the PCH operators first, as for PageAwards/PageLogs; `g_start*`/`g_PlayerName` declared on the former blank line 5),
    and FillList's two GetString calls written `MenuStr(..)` (menuruntime.h's PCH inline, FITTED: defers FillList and with it its
    caller ResetAlpha). Without the PCH `??_G` follows the ctor.
  * Academy: under the PCH StartExam still compiled in place (before `??_G` 0x46df30); its two `ListItemK(m_350, m_350->m_sel)`
    are `((CListBoxH*)m_350)->ItemAt(m_350->m_sel)` (PagesL_ext.h, the same body in the PCH; FITTED, code identical; `SelText()`
    changes StartExam's code). Object span was then 0x13 bytes long: PagesK_ext.h's `static inline FindGameObjectK` leaves an
    unreferenced local COMDAT (static, so fullcheck counts it); ResetAlpha calls the PCH's non-static `FindGameObjectL` (FITTED).
  * The pins stay: UA_FL_PINS and PA_SE_PINS are still needed under the PCH (0 pins: FillList / StartExam differ).
* Task-3 probe (natural form for PA_SE_PINS): the four switch-case reset runs as loops (`for (int k = 1; k < 7; k++)
  CareerK()->m_equip[k] = -1;`, own or shared counter, runs >= 2/3/6) unroll to the same size and get closer (363/365 identical
  instructions vs 351 without pins) but no pin count 0..40 at top, loop head or end then matches: rejected.
* pq1 lines sweeps (each statement line x the counts named): PageUboat SetupBoat 0x45e6a0 and PickBoatName 0x45c7f0 (113 / 19 lines x
  72, 76, 80): best 249 / 12 bytes = base; PageMissionOrder DrawOrders 0x476a80 (lines x 1..8, 12..32 step 4, 40): 2 bytes in all 368.
  PickBoatName with `n++` before `list->m_count++` in both identical arms: 16 bytes (one arm only: 479-byte size); not kept.

## 2026-11-11 tc4 pass (caller)
* PageNavigationMap Draw 0x4739b0: byte-identical (229/229) once IsPeriscopeRaised is not defined in the TU (probe: definition removed, re/experiments/tieclass/hidecallee.py). IsPeriscopeRaised 0x473850 is emitted before Draw, so in the original it was not compiled in this object before Draw: it belongs to PageHelp.obj (0x473540..) or its own TU, i.e. this TU starts at 0x473890. Link-level, not applied (PageHelp is a full member). Address-taken, noinline and static forms keep it known to c2.
* PageBinocular: `g_binocularHead` 5.0f plain .rdata head added (link task). PageReplay.h CReplayEntry GetClassID/IsKindOf added (vtable 0x523a60 slots 1..2).
* Measured open: DrawPlayerName (one cam dummy in the geom/names block flips esi/edi; if/else, nested tests, an unknown TransformPoint: identical), UpdateButtons (a switch caches 1 in eax but drops the 0 compare), GetSelection (sh3.exe caches 3 in edx), SwapCrew (`SCrewRec* pa` after pb: 47/54, b in ebx open), LoadSalvos (no `name` local: registers right, schedule off), OnEvent push esi, Activate (temps one off), BuildCrewPage slots.

### tc6 pass (hB), 2026-11-11 (item 102 and neighbours; sh3recheck 0 losses)
* PageUboat LoadTorpedo 0x45b2c0 (STUB, 1183 -> 1179 of 1211; exact 164 -> 253/305, n 99 -> 35): `int old` declared inside
  the `if` block (sh3.exe keeps it in ebx, `or ebx,-1`; with the function-scope local cl cached &m_items in ebx and spilled
  old), and the three `%s`T120`%d` sprintfs use the TU's `MenuString` inline as the matching sibling 0x45c9b0 does
  (sh3.exe calls GetString before loading the count). Left: sh3.exe re-reads m_torpPage in every case arm.
* Measured, not kept: FillGunLists 0x45ccc0 (sh3.exe gives case 1 its own `new` head with ecx-first loads, cross-jumped at
  `add eax,0x4b0`; case order, `g` placement, GunName vs direct GetString per arm (16 combos), decl orders: best
  d1111 183/274 but 923 bytes, not kept). PageTransfer Message 0x4664f0: `return MenuGroup::Message(..)` per arm (8
  combos): case 0004 returning gives n 156 -> 93 (1645 of 1656) but adds a constant-msg return copy sh3.exe lacks; case
  order / default: flat. PageTransfer FillFlotillas 0x466080: start/end written into the `if` as Message case 0004 does
  gives sh3.exe's test order (start compare before the end computation) but 957 bytes, exact 70 -> 80, n 74 -> 81
  (registers: this in ebp, n in memory); 6 statement orders: no convergence (lead). CareerUtils CountCrewQualifications
  (k scoping, header store orders: flat; the officer bodies are already per arm), ArrangeCrewForSide (QUOTAZ as
  `int(*)[2]`: no change; table in the loop body: 1360), MarkPromotions: not item-102 cases (register / reload ties).

## 2026-11-12 sf4 pass: the four link-failure source items (LNK2019 of full-member singles)
* **PageMuseum:** `CIniFile g_MuseumIni;` defined on the former blank line 6. Object: .bss 0x12c (the member's 0x5472f0-0x54741f
  with 4 bytes of pad), `$E1` (.text$yc) = sh3.exe 0x51b2a0 `push 0; push 0; mov ecx,g_MuseumIni; call [??0CIniFile(PBD,_N)];
  push $E2; call atexit; pop ecx; ret`, `$E2` (.text$yd) = 0x51c8a0 `mov ecx,g_MuseumIni; jmp [??1CIniFile]` (IAT 0x51d164/0x51d160
  name the same imports), XCU entry = 0x53b178. 24/24.
* **PageMissionOrder:** `unsigned int g_ObjectiveColors[3] = {0x3d2a9cff, 0x207220ff, 0xb72222ff}; int g_LineHeight = 5;` on line 8
  (the old `extern int g_LineHeight` line): .data `ff9c2a3d ff207220 ff2222b7 05000000` = 0x53cbd0-0x53cbdf. 13/13.
* **NetSettings:** FITTED .rdata device on line 27 (no code; items 99/107): `NS_RdataHead` (volatile stores of "Multiplayer" then
  "Ubi.Com", dead call `if (0)` in OnEvent) emits the two keys first; a novtable stub `CNetSinkStub : INetEventSink` with an inline
  ctor makes c1 generate the implicit `??0INetEventSink` at that point, which c2 compiles there with `??_7INetEventSink` = {_purecall}.
  The stub ctor itself is compiled late, so its holder `NS_Sink` is called dead from StartNetGame (the last function); from OnEvent it
  defers OnEvent to the end. .rdata = sh3.exe 0x51f61c-0x51f69b in order; the four device COMDATs are unreferenced (/OPT:REF drops
  them; not in the relink map). NetSettings.h unchanged. 13/13, emission order 0.
* **CLogList retired:** PagesF_ext.h's CLogList view (Get bound to 0x4b7e20, a second name for Logging's CLogbook::GetEntry) replaced
  by comment lines; GameShared.h's CLogbook view gains `CLogEntry* GetEntry(int i);` (same line as AddEntry; PCH header: the 46 /Yu
  users rechecked, 0 losses); PageRadioMessages uses CLogbook (`m_nCount`, `(CLogText*)m_pFirst`, `(CLogText*)GetEntry(i)` (was the CLogMessage view)),
  same code bytes (10/10), call target `?GetEntry@CLogbook@@QAEPAVCLogEntry@@H@Z`.
* Real links on the 37 base (run_members.py, private dirs): Museum, MissionOrder, NetSettings and Logging + RadioMessages all link with
  no LNK error at the original image size, each flipping 6..7 fold groups (+0x60 .text). Museum also shows a layout carve
  (sh3exe.py split_piece, INIT_DATA_EVIDENCE): its `$yc`/`$yd`/XCU ranges take in the next uncovered initializer (0x51b2c0 / 0x51c8b0 /
  0x53b17c, which constructs PageEffects-range .bss 0x547510, referenced by no code), so that initializer is dropped, and its .bss range is
  0x5472ec-0x547418 (should be 0x5472f0-0x547420), which shifts PageEffects' .bss by 8.

## 2026-11-15 fable1 pass: PageTorpedo / PageShell

* PageTorpedo `CPageTorpedo::Action` 0x40de40 MATCH (53 -> 54/55 with LoadLayout): the function's two guards are the TU-local inline
  predicates `TorpInGame()` / `TorpNetMode()` (on the `TorpFoldPin` line, FITTED, used only by Action). Each inlined call renumbers c2's
  optimizer temps by one; the temp numbers are the keys of c2's commutative-operand sort, which decides `[ebx+eax]` against `[eax+ebx]` in
  the tube loop (codegen-recipes item 148, c2-internals.md "Commutative operand sort").
* PageTorpedo `LoadLayout` 0x40bba0 and PageShell `LoadLayout` 0x4109f0 MATCH (PageShell 11 -> 12/13): TORP_LL_PINS / SHELL_LL_PINS
  (7 zero-trip loops; FITTED `#define` on the comment line above the annotation, macro on the brace line; window 6..8; listed in
  re/archive/tools/data/pinned_matches/sh3exe.json). Same mechanism: the gun loop's two induction temps sort the other way round once the
  later one wraps past temp number 1024. Line counts of both files unchanged (anncheck 0 mismatches).
