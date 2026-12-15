# menubase library - translation units in sh3.exe (vanilla 1.4b)

Piece E, between the mission code (SM_Mission.cpp ends at 0x4c9f37) and the first
linker import-thunk block (0x4d6640).  All functions are 16-byte aligned with int3 padding.

| TU | code | evidence | .rdata | .data / .bss |
|---|---|---|---|---|
| `.\menumanagers.cpp` | 0x4c9f40 - 0x4cafb0 | `__FILE__` refs 0x4ca490-0x4caa00; 0x4c9f40 (CMenuInput::Init) is called only by 0x4ca980 (CMenuInput ctor, from the `$E` initializer at 0x51b6a5) | 0x52c710 (`STRINGS`) - ~0x52c99c, incl. vtable 0x52c72c (CMenuStrings), 0x52c958 (MenuTexName, from menubase.h) and the double 0.2 at 0x52c908 | .data 0x53d148-0x53d220 (g_MenuKeys[53], g_MenuKeyCount); .bss 0x564d38-0x566058 (see ".bss / .data names") |
| `.\menubase.cpp` | 0x4cafb0 - 0x4ccd10 | `__FILE__` refs 0x4cafb0-0x4cc920 (lines 50-670) | 0x52c9a0 (`.\menubase.cpp`) - 0x52cb54: MenuItem/MenuText/MenuMaterials vtables 0x52cac0/0x52cadc/0x52cae8, MenuMoveController 0x52ca34, MenuTimerController 0x52ca70 | .data 0x53d220-0x53d238; .bss 0x566058 (g_MenuStrings) |
| `.\menucontrols.cpp` | 0x4ccd10 - 0x4d6640 | `__FILE__` refs 0x4cf5f0-0x4d5bb0; 0x4ccd10 is ~MenuControl (class 0x401), called only by control destructors; the inline functions of `menucontrols.h` (`__FILE__` e:\...\menucontrols.h) form the tail 0x4d5f10-0x4d6640 | 0x52cb58 (class-name table `char[20][16]`, 'Menu item' .. 'Anim Scroll') - ~0x52d590, control vtables 0x52cca0-0x52d4d8 | .data 0x53d238-0x53d250; .bss 0x566194-0x5661ac |

Header-inline functions that ended up elsewhere: `MenuTexName` ctor/IsKindOf (menubase.h line 42)
at 0x4caf10/0x4caf80 inside menumanagers' block; several MenuItem inline virtuals were folded
by /OPT:ICF into earlier TUs (0x4085d0, 0x4085e0, 0x4085f0, 0x408600, 0x4c4d80, 0x4af2b0, 0x516bd0).

`MenuGroup::Action` (0x4d6350) and `MenuPage::Action` (0x4d6460) are *not* inline: they are
defined in menucontrols.cpp after UpdateMenuTooltip (2026-11-04). Evidence: PageMessage emits
MenuGroup's vtable (0x520668) and ~20 page vtables point at 0x4d6460, yet the only copies are in
this TU's tail; an inline body would have been kept in the first (earliest) page object. Both
match out of line (Group::Action reads the events through `CMenuInput::HasEvent(bit)`).

## Function order (verified with cl 13.10.3077 /O2)
Functions are emitted in source order, except that a function calling a function of the same
TU that is defined *later* in the source is deferred to the end of the TU (still in source
order).  This explains why e.g. CMenuInput's ctor/dtor/Lock/LoadCursors/Update (source lines
~45-170, LoadCursors' `new` on line 106) sit at 0x4ca980-0x4caf00, after CMenuStrings (line 641),
and why MenuMaterials::SetBitmap (lines 92-137) sits at 0x4cc320.

### menubase.cpp: sh3.exe's order read back into the definition order (fableB8, 2026-11-15)
sh3.exe: in place 0x4caf10 .. 0x4cc210 (MenuTexName ctor / IsKindOf, MenuMaterials copy ctor, SetUV, Alloc, .., the
controllers' members, MenuTimerController::Reset), then `??_GMenuTexName` 0x4cc230, Ease, SetBitmap, Free, MenuItem::Action,
SetAnimation, `??_GMenuMoveController` 0x4cc900, the MenuItem ctor, GetClassID, IsKindOf, the copy ctor, the destructor,
`??_GMenuItem`. menubase.cpp compiles to exactly that order now (43/43, sh3match prints no order note; before: breaks at
0x4cafb0, 0x4cb090, 0x4cba10). It is two end sweeps over a deferred list in definition order (re/archive/docs/cl-emission-order.md,
"Reading an end phase back: menubase.cpp"):
* **Sweep 1** = Ease, SetBitmap, Free, Action, SetAnimation, `??_GMenuMoveController`, in definition order. So Ease is defined
  in front of SetBitmap (the top of the file, with its two globals, sh3.exe's first `.data` items), Free and Action between
  SetBitmap (line 92) and SetAnimation (line 531), and MenuMoveController's class behind SetAnimation: the class is private to
  menubase.cpp (the header only declares `CreateMoveController`, which returns the base type), so its `??_G` gets its IL at
  the class and comes out behind SetAnimation. Each of the five functions waits for something compiled at the end of the TU:
  Ease for the `ClampMin` template instance, SetAnimation for `SafeDelete` (the same helper explains the doubled test in
  `~MenuItem`: `while (m_children) SafeDelete(m_children)`), SetBitmap and Free for `MenuMaterials::ReleaseMat`, an inline
  member defined behind both (their shared `refs = refcount; DeleteMe(); if (refs < 2) m_mats[i] = 0`), Action for Ease.
* **Sweep 2** = the MenuItem ctor, copy ctor, destructor and `??_GMenuItem`: they wait for `~MenuMaterials` (in-class, never
  emitted), which stands early in the list and waits for Free; Free is compiled in sweep 1 behind it.
* `??_GMenuTexName` stands in front of Ease because `MenuTexName::~MenuTexName()` is an ordinary out-of-line function defined
  behind `MenuTimerController::Reset`: cl emits the scalar deleting destructor right behind it; the destructor's own copy is
  inlined into it and dropped by /OPT:REF.
* Line budget: `__LINE__` 50 .. 670 unchanged (anncheck 0 mismatches). Free fills the 17 blank lines in front of the MenuItem
  ctor; Action (35 lines) sits in front of SetAnimation, the room made by 26 filler lines (blank / comment-only) between
  lines 276 and 530 and by statements joined on one line (6 lines in Action, 8 in MoveTo / SetParent / GetAbsPos / HitTest). The comments that went with those lines: MoveTo's immediate branch
  writes `m_h = h > 0 ? h : 0.0f` (the if / else form copied h as an int and cached 0 in a register, 234 bytes); SetAnimation's
  AddVec3 helper reads m_x / m_y / m_z through one pointer and loads each key value first (159 bytes written out).
* **menubase.h, FITTED form:** the header's token stream is unchanged for every other includer (`MENUBASE_CPP` guards:
  `MENUBASE_BODY`, `MENUBASE_OWN`, `#ifndef MENUBASE_CPP` around MenuMoveController, all on lines that were blank). The plain
  form (class removed, destructor declared only, ReleaseMat declared) flips two heap ties of the /Yu pages whatever the
  combination (32 header variants over 4 bench TUs): `CPageVideosettings::Message` 0x471cd0 (4 bytes, frame slots) and the
  position of the PCH inline `MenuStr` in PagePatrolHist / the adjustor thunks of PageBarracks / PageTorpedo (order breaks).
* SetBitmap's frame (`mats` against a 4-byte temp, equal weights) follows which functions c2 compiled before it: with the
  definition order above it is sh3.exe's without a device; a `SafeFree` template in `~MenuTexName` plus `ClampMin` in Ease, or
  the class left in the header, swap the two slots (c2frame: the temp `#598` in front of / behind `_mats` in the candidate list).

## Boundary uncertainty
0x4ccd10-0x4cf5f0 (MenuControl, drawing helpers, Static bmp/Static text) contains no
`__FILE__` reference; it is assigned to menucontrols.cpp because every function there belongs to
the control classes and ~MenuControl is called only from control code.

## Include spellings
* menubase.h / menucontrols.h: included as "menubase.h" / "menucontrols.h" from the .cpp, giving
  `e:\ubi_projects\silenthunter_root\silenthunter3\src\menubase\menubase.h`.
* `../Menubase/menuruntime.h` (0x51e7b4) and `../Menubase/menucontrols.h` (0x51fa3c) are used by
  the game-menu code at 0x406fb4.. (another project compiled with `/I ../Menubase/`), not by
  these TUs; menuruntime.h here declares CMenuInput / CMenuFontList / CMenuStrings.

## Flags
`/O2 /MD /W3` - no `/GS` (no __security_check_cookie although LoadCursors, FindString, ...
have char arrays) and no `/EHsc` (no EH frames anywhere, although LoadCursors has a local
CIniFile with a destructor).

## .bss / .data names
cl lays out a TU's .bss/.data in symbol-hash order. The globals are therefore plain
(non-member) variables, and their names were chosen with re/archive/tools/sh3_hashchain.py so
that the order reproduces sh3.exe. Where a readable name doesn't fit, it carries a short
suffix (`g_MenuFocus_p3`). sh3match verifies the layout of every section:
* menumanagers.cpp .bss 0x564d38: g_MenuInputLocked, g_MenuKeyMap, g_MenuOverControl_v4,
  g_MenuShowCursor_i4, g_MenuInputCaptured_g3, g_MenuUnused1_c6, g_MenuUnused2_m8
  (0x565544/8, never referenced), g_MenuPrevTexRestore_g1, g_MenuShowFrames_z0,
  g_MenuFocus_p3, g_MenuHover_m5, g_MenuInput (0x565560; its ctor and dtor are noinline,
  because the original initializer calls them).
  .data 0x53d148: g_MenuKeys, g_MenuKeyCount.
* menubase.cpp .bss 0x566058: g_MenuStrings. It must be defined in menubase.cpp: in a TU
  that also defines its constructor, cl initialises the vfptr statically and moves the
  object to .data. .data 0x53d220: g_MenuInputFree, g_MenuEaseKeys.
* menucontrols.cpp .bss 0x566194: g_MenuLastNavKey, g_MenuEventSink, g_MenuTipTimer_g9,
  g_MenuTipControl_z5, g_MenuFirstClass_f1, g_MenuClassCount_t8.
  .data 0x53d238: g_MenuStateDigits, g_MenuTipEnd, g_MenuTipDelay, g_MenuTipFade,
  g_MenuScrollSpeed.
* The dynamic initializers and atexit stubs are annotated as well: 0x51b6a0/0x51cca0
  (g_MenuInput) and 0x51b6c0/0x51ccb0 (g_MenuStrings).

## Registry (menuruntime.h)
`TMenuRuntimeClass<T>::Create` holds sh3.exe's `new(__FILE__, 24)`, so it must stay on
line 24 of menuruntime.h. The registry base ctor (0x4d6580) and Find (0x4d6620) live in
menucontrols.cpp, and their statics are at 0x5661a4/0x5661a8.

## menucontrols.cpp: blocks not in address order
To keep `MenuListBox::SetType` on its `__LINE__` (3338), these blocks sit at the end of
menucontrols.cpp instead of at their address positions. sh3match reports them under
`emission_out_of_order`. A pure source build needs them moved back, with the padding
re-planned.
* `UpdateMenuTooltip` (0x4d6220) and the class registry (0x4d6580, 0x4d6620).
* CheckBox/Radio/Slider Draw/Action (0x4d04d0, 0x4d0870, 0x4d0af0, 0x4d0ec0, 0x4d10f0).
* ListBox Action/Draw (0x4d3130, 0x4d2ae0) and HorizList Draw/Action (0x4d3eb0, 0x4d3a30).
* The check-box/radio/list-box helpers (0x4d0410-0x4d04a0, 0x4d0c90, 0x4d0cf0,
  0x4d2340-0x4d23c0) and the ScrollText/Slider bitmap setters sit in the padding gap
  before the EditBox code.

menucontrols.cpp is padded only with `menubase_ctl_pad.py` and `re/archive/tools/menubase_ctl_cpad.txt`.
Do not run `menubase_pad.py` on it: that tool collapses every blank run in the file.

## Changes made by the SH3 agent (counts unchanged: menumanagers 34/37, menubase 34/43, menucontrols 154/185)
* `MenuGroup::OnClose` is declared out of line in menucontrols.h and defined (empty) in
  menucontrols.cpp, on a line that used to be blank (no __LINE__ shift).  This TU still inlines
  it (/Ob2); the game's pages call it (ICF copy 0x4c4d80), which fixes 0x40abd0 and 0x474750.
* `MenuButton::SetPartBitmap` (same body as MenuEditBox's, ICF-folded into 0x4d1820) is declared
  and defined on one former blank line each.
* `MenuListBox::GetItem` is an in-class `__declspec(noinline)` inline (never inlined by the game;
  its copy 0x4529c0 is in piece G), declared on a former blank line.

## Changes by worker TQ (2026-11-03)
* menubase.h: MenuItem::GetInput / GetStrings / Reset are in-class inline bodies (extern
  g_MenuInput / g_MenuStrings declared before the class).  Their copies are Game.cpp's
  0x4085d0/0x4085e0/0x408600 (with ResetAlpha 0x4085f0), into which /OPT:ICF folds all others.
* 0x4d4c40 ??_GMenuStatBmpArray MATCH (menucontrols 155 -> 156/186): ~MenuStatBmpArray is now
  declared in menucontrols.h and defined out of line in menucontrols.cpp (on the three lines of
  the former "not annotated" note, so no __LINE__ moves).  /Ob2 inlines it, and ~MenuControl
  within it, into the ??_G; the unreferenced ??1 COMDAT is dropped by /OPT:REF.

## Logic audit (2026-11-04, worker MW; menubase.cpp and menucontrols.cpp)

Method as in Mission/TU_MAP.md "Logic audit" (`re/archive/tools/sh3_audit.py`, then the disassembly by
hand). `literal_scan.py sh3exe`: 0 suspects, 0 informational in both TUs (before and after).

### Behaviour fixes
None found: every call target of the flagged functions resolves to the original's (aligned
cross-check), no constant differs by value, and the compare forms read by hand agree.

Shape-only change: MenuItem::Action 0x4cc640 now MATCH (menubase 34 -> 35/43): the
`g_MenuInputFree` test reads the global again (`if (g_MenuInputFree && m_state != 0)`), not the saved
copy; that is what makes cl keep the flag in cl and duplicate the restore on both loop exits.

### Audit table (V = logic verified by hand, U = unverified)
| TU | STUB | V/U | remaining difference |
|---|---|---|---|
| menubase | 0x4caf10 MenuTexName ctor | U | fingerprints identical (5 bytes) |
| | 0x4cb480 MoveTo | V | zero register for the m_z/m_to[2] stores; store order of m_to |
| | 0x4cba40 DrawFrame | U | draft; original loads 0.0/1.0 where ours stores immediates |
| | 0x4cc270 Ease | U | fingerprints identical |
| | 0x4cc320 MenuMaterials::SetBitmap | U | draft (names/frame) |
| | 0x4cc810 SetAnimation | U | field offsets in a different order (draft) |
| | 0x4cc920 / 0x4ccab0 MenuItem ctors | U | vtable names; zero register (ebp) for null stores |
| menucontrols | 0x4cce80 / 0x4ccee0 LinkMenuItemsH/V | U | fingerprints identical (9 bytes) |
| | 0x4ccf50, 0x4cd620, 0x4cda70 DrawBitmap* | U | fingerprints identical; scheduling |
| | 0x4ce060 DrawScrambledText | U | one displacement |
| | 0x4ce5c0 MenuGroup copy ctor | V | m_defaultFocus store scheduled after the array ctor's dead add |
| | 0x4ce660 SaveScrollOrigin | U | fingerprints identical |
| | 0x4ceeb0 / 0x4cf0b0 MenuStatBmpArray Draw/Action | V (Action) | Action: tail flow equal (audit extent was cut at 0x4cf440) |
| | 0x4d04d0 MenuCheckBox::Draw | U | draft |
| | 0x4d1860 MenuEditBox::Draw | U | fingerprints identical |
| | 0x4d2400 SetItem, 0x4d2620 InsertItem, 0x4d2900 Grow | U | fingerprints identical |
| | 0x4d2500 AddItem | V | switch case layout |
| | 0x4d2ae0 MenuListBox::Draw | U | BeginDrawPrimitive called through a pointer in ours |
| | 0x4d3920 SetType | U | jcc kinds (block order) |
| | 0x4d3a30 MenuHorizListBox::Action | V | int->float temp in y's slot instead of right's (frame, item 29) |
| | 0x4d3eb0 MenuHorizListBox::Draw | U | fingerprints identical |
| | 0x4d48f0 UpdateScroll | U | compare forms (test ah,5 vs 1/41h) |
| | 0x4d4f30 .. 0x4d5bb0 control ctors (8) | U | vtable names only |
Totals: 36 non-matching annotations (menubase 8, menucontrols 28); 6 verified, 30 unverified.

## 2026-11-10 sweep (helper hB)
menucontrols 158 -> 162/186 (sh3match on the live tree; no function lost).
* MenuGroup copy ctor 0x4ce5c0 MATCH: `for (k < 2) m_scroll[k] = src.m_scroll[k];` (loop of two, item 37).
* MenuGroup::SaveScrollOrigin 0x4ce660 MATCH (FITTED): `for (k < 2) m_scroll[k].origin = (&m_x)[k];`.
* MenuSlider ctor 0x4d5570 MATCH (FITTED order, permutation search of the last 4 stores): m_104, m_focusable, m_108, m_frame.
* MenuButton ctor 0x4d5010 MATCH (FITTED order, greedy search): m_sounds[2], [3], m_focusable, m_sounds[0], [1], m_124,
  m_frame, m_138 last.
* Dead ends: MenuHorizListBox::Action 0x4d3a30 (int->float temp slot; x/y declaration position, ?: forms, w local, stmt
  order: 4 B); LinkMenuItemsH 0x4cce80 (sh3.exe keeps the wrap block's load of first->ID after the store to first->m_nav[2];
  prev/cur, swapped stmts, `wrap && cur`: no); InsertItem 0x4d2620 / SetItem / AddItem (inline strcpy registers rotated
  eax/ecx/edx; locals for dst/len/items: no; not an ordinal tie, 20 residues identical); MenuCheckBox ctor 0x4d5250
  (greedy: 53 -> 42 only, not applied: the last frame-loop iteration is scheduled after the m_sounds stores in sh3.exe);
  MenuEditBox copy ctor 0x4d5880 (greedy over the first 3 statements: no gain).
* Needs a header change (menubase.h is shared, not done): MenuTexName ctor 0x4caf10 (5 B): sh3.exe stores fileName
  after loading the strcpy source; worth trying `fileName = (char*)EngAlloc(..); strcpy(fileName, name);` in menubase.h.

## 2026-11-10 second sweep (helper hB2)
menucontrols 161 -> 166/186 (progress JSON; sh3match prints 167 annotated); menubase 35/43 and menumanagers 34/37 unchanged.
No function lost (per-TU MATCH address sets compared before/after each change). No logic changes.
* LinkMenuItemsH 0x4cce80 / LinkMenuItemsV 0x4ccee0 MATCH (FITTED): the wrap block reads first->ID through a reference
  (`MenuControl*& f = first; cur->m_nav[3] = f->ID[0];`), so the load stays after the store to first->m_nav[2] (item 5).
  `unsigned int* fid = first->ID`, re-walking the va_list and `int k = 2; m_nav[k]` match too; a cast to MenuItem* does not.
* MenuListBox ctor 0x4d5960 MATCH: item 21 `int n = m_itemLen;` for the item EngAlloc (28 -> 10), then `m_158 = p9;` after
  `m_focusable = focusable;` (search, FITTED order; 10 -> 0).
* MenuListBox::Grow 0x4d2900 MATCH: item 21 locals for both sizes (`int sz = m_maxItems + n; .. EngAlloc(sz * 4 ..)`, and
  `int len = m_itemLen;` in the item loop). Each alone: 11 / 7 bytes.
* MenuScrollText copy ctor 0x4d4f30 MATCH: `m_138 = src.m_138;` right after `m_134 = src.m_134;` (src copies first, then the
  constant stores; found by the greedy search).
* Dead ends (do not repeat):
  * MenuCheckBox ctor 0x4d5250: steepest-descent move-one-line search with the frame loop as one unit: 42 at best (m_frame
    before m_130). Sound stores fused into the frame loop (`m_sounds[i] = i < 2 ? 0xff : -1`): 39 (the 0xff stores are then
    hoisted to the top). Also no: sounds first, two loops, B/A order, chained `a = b = 0`, a sound loop, loop of 3, params first.
  * MenuEditBox copy ctor 0x4d5880: all 720 orders of the 6 statements after the EngAlloc: best 16 (`m_cursor, m_100,
    *m_text, ...`), not 0. A `char* t` local, `m_text[m_cursor]`, m_cursor before the alloc: no.
  * MenuListBox copy ctor 0x4d5bb0: the original reloads this->m_maxItems for the EngAlloc size; only an indirection
    (`int& mx = m_maxItems;`) gives that (728 -> 173 positional), with `int n = m_itemLen` and the tail search 122. Not applied
    (FITTED reference, no match); the EngAlloc IAT load position (ebx) is still early. `src.m_maxItems` reads the wrong object.
  * SetItem 0x4d2400 / AddItem 0x4d2500 / InsertItem 0x4d2620: item 21 for `strlen(text) + 1`, a char* for the strcpy target,
    a strncpy length local, an index local: no change (21 / 19 / 9).
  * Ease 0x4cc270 (menubase.cpp): the original has tan[] below c and spills u2 (`fst [esp+0x10]`, inside tan's slot range).
    tan[2]/tan[3], a single `float m0` (Kernel ComputeValue form: frame 0x1c, too small), u2 stored into tan[2], references,
    term orders, double u: no (35-41).
  * MenuItem ctor 0x4cc920: greedy over the first 12 stores: 113 -> 107 only; swapping name store/strcpy is far worse.
  * CMenuInput::UpdateMouse 0x4ca120 (menumanagers): the original keeps the redundant `|| dragging` re-test in bl and reloads
    m_dragging in the else arm; every member/local/OR-assign/flag form tried is simplified the same way by cl.

## 2026-11-10 second sweep (caller): MenuTexName ctor
* MenuTexName ctor 0x4caf10 (menubase.h, emitted by menubase.cpp) MATCH: `strcpy(fileName = p, name);` (FITTED: the store sits in
  the call argument, so it is scheduled after the `name` load as in sh3.exe). `fileName = EngAlloc(..); strcpy(fileName, name);`
  (the suggested form) is worse (20 bytes), `strcpy(p, name); fileName = p;` 62, `fileName = strcpy(p, name)` 40. menubase 35 ->
  36/37 by a per-TU MATCH-set comparison (menumanagers 34, menucontrols 166 unchanged); full sh3recheck: 0 losses.

## 2026-11-10 third sweep (helper hB3)
menucontrols 166 -> 170/186 (per-TU MATCH-set comparison before/after: 0 lost; menubase 36/43 and menumanagers 34/37
unchanged, menubase.cpp/menubase.h untouched). No logic changes.
* **Redundant parentheses change cl's x87 evaluation order.** `(w - tw) + 2.0f` and `w - tw + 2.0f` parse to the same
  expression in C, but cl 13.10 compiles them differently: with the parentheses the sum is evaluated later, between the
  argument pushes. Removing them (no FITTED structure, plain C spelling) matched three functions:
  * DrawBitmapThreeSlice 0x4cd620 MATCH (69 B -> 0): `w - tw + 2.0f`, `x + w - cap`, `uEnd + uMid - u0`.
  * DrawBitmapNineSlice 0x4ccf50 MATCH (125 B -> 0): `tw = w - tw + 2.0f; th = h - th + 2.0f; x2 = x + w - cw;
    y2 = y - h + ch;` (only the tw/th pair: 75 B, only x2/y2: 61 B).
  * MenuEditBox::Draw 0x4d1860 MATCH (34 B -> 0): the three caret x expressions written without the parentheses around
    their left-associated sums (`x + m_w - rest - (caretW - curW) / 2`, ...). Each one alone: 22-23 B.
  The same removal changes nothing in DrawBitmapRotated, MenuCheckBox::Draw, MenuListBox::Draw, MenuHorizListBox::Draw
  (their differences are elsewhere). Script used: a scanner for parentheses around a sum at the start of an expression
  that is followed by `+`/`-`, around a product inside a sum, or around a whole argument (scratch, removed).
* MenuListBox::AddItem 0x4d2500 MATCH (19 B -> 0): item 37, the nested positive test `if (m_numItems < m_maxItems) {
  switch .. return ++m_numItems - 1; } return -1;` puts the -1 return after the block as in sh3.exe. The EngAlloc line
  stays on 2787 (one more padding line; `} return -1;` shares a line so 0x4d25f0's annotation stays on 2794).
* Dead ends (do not repeat):
  * InsertItem 0x4d2620 / SetItem 0x4d2400: the same nested positive test (InsertItem: `if (pos < m_numItems &&
    m_numItems < m_maxItems) {..}`, also as two nested ifs; SetItem: `if (idx < m_numItems) {..}`) leaves the 9 / 21 B; switch case orders (all 6 permutations),
    `default: break;`, `strcpy(m_items[pos] = EngAlloc(..), text)` (51 B), references/pointers to m_items for the strcpy
    target: no. A 64-residue typedef sweep in front of SetItem is flat (21 B everywhere). sh3.exe's AddItem uses the same
    inline-strcpy registers as ours (ecx src / edx dst / al), Set/InsertItem rotate them (eax / ecx / dl) in every case
    of the function, so the lever is something function-wide; not found.
  * MenuHorizListBox::Action 0x4d3a30 (int->float temp in top's slot instead of x's): x/y/top/bottom/mx/right
    declaration positions (block or function level), y/x order, tex first, an int `w` local, arrowH before arrowW:
    identical code.
  * MenuListBox::SetType 0x4d3920 (sh3.exe has a dead `cmp eax, eax / jne exit` after the itemLen test): every third
    conjunct tried (`m_type == type` both ways, `type == 1`, `1 == type`, `m_type == 1`, `!(type - m_type)`, xor/sub
    forms, `<=`/`>=`, also with `type != m_type` first and with/without parentheses) either folds (152 B) or keeps `type`
    live in a register (`1 == type`: 55 B, sh3.exe's size, but a `cmp edx, eax`). Not kept.
  * MenuItem ctor 0x4cc920 (113 B): three real findings, 113 -> 25 together, not kept (no match): `memset(m_anim, 0,
    sizeof(m_anim))` gives sh3.exe's `lea edx,[esi+0x90] / xor ecx,ecx / two register stores` (and its size 334);
    `strcpy(this->name = p, name)` fixes the name store order (item 49); `ID[1]` and `m_state` stored through a pointer /
    reference (`unsigned int* ids = ID; ids[1] = ..`, `int& st = m_state; st = 1;`) keep the two immediates in source
    order. Left: `pop edi` sits after the m_to stores in sh3.exe. A full move-one search of all 31 statements on top of
    the three changes: 25 at best; m_from/m_to through pointers or reverse loops: 49-62.
  * MenuCheckBox::Draw 0x4d04d0: sh3.exe re-reads `m_mats[bmp]->textures[0]` (+0x30 member) for the height; a
    reference/pointer for the first read (`MenuMaterial*& mr = m_mats[bmp]`, `&m_mats[bmp]`, `MenuMaterial** mm =
    m_mats`), no `mat` local, and a ternary/if/double bh: still CSE'd (754 / 707 B).
  * DrawBitmapRotated 0x4cda70: the parentheses removal in the vertex initialisers: 816 -> 829 (frame layout dominates).

## 2026-11-10 seventh sweep (helper hB7)
menubase 36 -> 39/43 annotated (MATCH set 35 -> 38: MoveTo 0x4cb480, SetAnimation 0x4cc810, copy ctor 0x4ccab0), menucontrols 171 ->
172/186 (MATCH set 170 -> 171: MenuListBox copy ctor 0x4d5bb0); menumanagers untouched. Per-TU MATCH-set comparison before/after:
0 lost. No header changed (menubase.h / menucontrols.h untouched). No logic changes. menubase unit tests pass.
* **Members read through a pointer to the first one.** sh3.exe addresses m_x/m_y/m_z as [edi], [edi+4], [edi+8] with edi = &m_x
  (the pointer also passed to Assign). SetAnimation 0x4cc810 (159 -> 0): the key loop calls a TU-local `static inline AddVec3(float*
  v, const float* a)` (FITTED) with `anim->keyValues + i * 3` and `&m_x` (the key address as an argument loads each key first,
  `fld [eax+edx]` before `add eax,edx`), and its last element is `float t = v[2]; v[2] = t + a[2];` (fld order; 2 bytes otherwise).
  MoveTo 0x4cb480 (234 -> 0): `float* p = &m_x; m_from[k] = p[k];` (FITTED) keeps the copies behind the m_moveT / m_moveSpeed stores,
  and `SetVec3(m_to, x, y, 0)` (menubase.h) gives the m_to store order; the immediate branch's `m_h = h > 0 ? h : 0.0f;` (sh3.exe:
  fld/fstp in both arms, as m_w) also removes the cached zero register (the if/else copied h as an int and kept 0 in edx).
* **MenuItem copy ctor 0x4ccab0 MATCH (370 -> 0):** `memset(m_anim, 0, sizeof(m_anim))` (item 17): the two separate pointer zero
  stores made cl cache 0 in ebp for the whole function (every null test became `cmp r, ebp`).
* **MenuListBox copy ctor 0x4d5bb0 MATCH (128 -> 0), four pieces:** (1) `int& mx = m_maxItems; m_items = new(__FILE__, __LINE__)
  char*[mx];` (FITTED reference: sh3.exe reloads this->m_maxItems after the copies; the inline operator new[] is item 57's extra temp
  for the scratch rotation); (2) `m_items[i] = new(__FILE__, __LINE__) char[m_itemLen];` (same temp, strcpy registers); (3) the
  m_sounds copies as a `for (k < 4)` loop (the EngAlloc import load then lands at the third copy instead of next to the vptr stores);
  (4) tail order m_128 before the two flags, m_154 after m_12c (two greedy move-one rounds, FITTED order).
* MenuItem ctor 0x4cc920: hB3's three findings (113 -> 25) re-measured; chained, pointer, loop and SetVec3 forms of the m_from/m_to
  zeros do not move the late `pop edi` (25-62). Not kept.
* Dead ends this sweep: MenuEditBox copy ctor 0x4d5880 (26: `new(__FILE__, __LINE__) char[len + 1]`, a `char* t` local, `m_text[0]`,
  a sound loop: identical code; the scratch rotation after EngAlloc is one register off from the first copy on); MenuHorizListBox::Action
  0x4d3a30 re-read only (the int temp shares x's slot in sh3.exe, top's in ours).

## 2026-11-11 ninth sweep (helper hB9)
menubase 39 -> 40/43 (SetBitmap 0x4cc320), menucontrols 171 -> 173 MATCH set (MenuStatBmpArray Draw 0x4ceeb0 and Action
0x4cf0b0), menumanagers 34/37 (LoadCursors 323 -> 91 bytes). Per-TU MATCH-set comparison before/after every change: 0 lost;
full sh3recheck 0 losses; menubase unit tests pass. No header changed. One logic fix (UpdateScroll).
* **SetBitmap 0x4cc320 MATCH (540 -> 0).** (1) the grow loop copies each uv row with `memcpy(uv[k], m_uv[k], sizeof(uv[k]))`
  (sh3.exe reads m_uv once per row and copies through a register, codegen-recipes item 30); (2) the else branch re-reads
  `m_mats[i]` at every use (no `old` local; sh3.exe's dead `lea eax,&m_mats[i]` / `mov eax,ecx` come from that).
* **MenuStatBmpArray::Draw 0x4ceeb0 MATCH (161 -> 0):** the vertical-bar uv[3] value as a local `v` stored into uv[3] last
  (sh3.exe keeps it on the x87 stack for uv[1] and stores it after).
* **MenuStatBmpArray::Action 0x4cf0b0 MATCH (288 -> 0):** the two release tests are `g_MenuInput.HasEvent(4)` / `HasEvent(3)`
  (sh3.exe `shr eax,4 / test al,1`, the LCLICK test stays a byte test), and the LRELEASE block has one tail:
  `if (IsMouseOver(this)) Message(0xaaaa0004..); g_MenuInputCaptured_g3 = true;` falling through to the final
  MenuControl::Action (the early `return` duplicated it; same behaviour).
* **MenuListBox::Draw 0x4d2ae0 1075 -> 121 (original size):** the arrow materials are chosen by `if (m_15a) cam->BeginDraw..
  (m_mats2[3], 4, false); else ..(m_mats2[2], ..);` instead of a ternary argument: sh3.exe pushes 4/false before the test and
  the material in each arm, and BeginDrawPrimitive is then not cached in ebp, which frees ebx/ebp for arrowH/arrowW (the old
  "itemH in ebx" register story was this). Left: the frame order of the scalars (left, itemW, a, arrowW, i, itemH, arrowH, y,
  x, text in sh3.exe).
* **MenuHorizListBox::Draw 0x4d3eb0 591 -> 3:** the same if/else arrow calls; `float w = m_w - 10.0f - arrowW * 2.0f;`;
  DrawScrambledText takes `int format` (sh3.exe pushes the whole m_format dword at that call, while the DrawText calls load the
  16-bit `(unsigned short)m_format`; the mangled name of the TU-local 0x4ce060 changes, nothing else references it). Left:
  `mov ecx,esi` before `push edi` at the final MenuControl::Draw (forms tried: camera/cam/void* cast, written-out test, 64
  ordinals before the function: flat).
* **MenuCheckBox::Draw 0x4d04d0 754 -> 707:** `float bh = m_uv ? (float)..height * m_uv[bmp][3] : (float)..height;` (sh3.exe keeps
  bh on the x87 stack across the m_uv test). Left: sh3.exe reloads the whole `m_mats[bmp]->textures[0]` chain after the
  validity test (ours CSEs it), and removing the parentheses of `(m_w - (float)m_108) - 7.0f` etc. improves the alignment
  but not the byte count (not kept).
* **UpdateScroll 0x4d48f0 (206, unchanged bytes), logic fixes:** case 1's clamp is `fabs(pos) >= fabs(range)` (sh3.exe 0x4d49de
  `test ah,41h / jp`: the clamp also runs at equality; ours was `>`), and case 3's direction is `range >= 0 ? 1.0f : -1.0f`
  (0x4d4a08 `test ah,1 / jne` to -1: NaN reads -1). Left: case 0's `mode = 1` jumps into case 3's copy in sh3.exe, ours
  merges `pos = 0` instead (if/else order, `break` forms, comma, store order: no change).
* **DrawFrame 0x4cba40 1203 -> 800 (still STUB; size 1350 vs 1366).** Rewritten from the per-access frame map: right is
  `.. - 1.0f` in each branch, `dash <= 0`, `off = phase - period * 0.5f` before `half` (sh3.exe stores off first and keeps half on
  the stack), start/first as ternaries, and one block per edge with its own locals (`y = top` / `x = left` copies for the
  address-taken edges: the value sh3.exe keeps in ebp; first segment `s`, loop `p`, `len` as a MIN ternary). The loops are
  `for (; p + period < right; p += period)` / `for (; p - period > left; p -= period)` (the int copy `p = n` and the reload of p
  are sh3.exe's). Left (R10 instructions): sh3.exe evaluates `period + p` with period first in both increasing-edge loops (fld
  period / fadd [p]); ours `fld p / fadd period`. Not moved by: operand order, `p = period + p`, named n (copy-propagated),
  for(;;)/break, references or pointers to p, `float p[1]`, `(double)period`, declaration order of all locals, 64 ordinals
  inside the function.
* **LoadCursors 0x4caa00 323 -> 91:** the name scan is `for (i = 0; i < MAX; i++) { if (!p) break; ...; if (!strcmpi(..)) break; }`
  (sh3.exe tests p at the top of every iteration and again after the loop; cl folded our `while (p)`). Left: the c/count scratch
  registers (c reloaded at the loop top in ours) and 8 more bytes of frame in ours; c loop forms (`++c` argument, while,
  `count > c`, declarations outside, an `n` copy) change nothing.
* Dead ends this sweep: DrawScrambledText 0x4ce060 (needs one more IL reference to `text`: a volatile-sink calibration gives
  everything but the sink; strlen in the loop condition, a `t` copy, `*(text + i)`, an if/else on font: no form found);
  CMenuInput::Update 0x4cac30 (sh3.exe calls ClearKeys out of line in the LCLICK and RCLICK blocks and StartLeftClick too, the
  other ClearKeys are inlined; ours inlines all; not investigated further).

## 2026-11-11 tenth sweep (helper hB10)
menubase 40 -> 41/43 (DrawFrame 0x4cba40), menucontrols 174/186 (MenuListBox::Draw 121 -> 56 bytes), menumanagers 34/37
unchanged. Per-TU MATCH-set comparison of the progress JSONs before/after: 0 lost. No header changed, no logic change.
vftable_check on fresh menubase/menucontrols objects: 0 mismatched slots; menubase unit tests pass.
* **MenuItem::DrawFrame 0x4cba40 MATCH (800 -> 0, 1366 bytes).** Two pieces, both FITTED forms of the same behaviour:
  (1) no `period` local: `(float)dash` is written at each use. cl CSEs it into one compiler temp, which lands in dash's
  argument slot and is loaded *first* in every commutative sum (`fld [tmp] / fadd [p]`, `base = (float)dash + off`):
  hB9's open "`period + p` operand order" (800 -> 82, size 1350 -> 1366; the original's fstp/reload of p and the loop
  alignment padding come with it). (2) The edge walkers are two function-level floats `x, y`: the horizontal edges set
  `y = top` / `y = bottom` and iterate x, the vertical edges set `x = left` / `x = right` and iterate y (82 -> 47 with one
  function-level `p`, 10 with p for the horizontal and a second variable for the vertical edges, 0 with x/y, i.e. the
  fixed-coordinate copies are the same variables). Search used: 65 assignments of {fn p, fn q, block p} to the four
  edges, then the x/y form.
* **MenuListBox::Draw 0x4d2ae0 121 -> 56 (still STUB):** the arrow DrawBitmap arguments without parentheses,
  `x + m_w - arrowW`, `y - m_h + arrowH` (item 51: with them cl evaluated the sums after the pushes; sh3.exe computes them
  before). Left: itemW and itemH sit in other frame slots (sh3.exe: left, itemW, a, arrowW, i/border, itemH/rows,
  arrowH, y, x, text from 0x10; ours itemW after arrowW and itemH/rows at 0x30), and the loop index lives in edx in
  sh3.exe (ecx in ours).
* Dead ends this sweep (do not repeat):
  * MenuListBox::Draw frame: arrays (`lw[2]` = left/itemW, `wh[2]`, `r[3]` via references: worse, 140 B), every
    declaration position of itemW/itemH/left/a/i/x/y/text (function top, block, separate lines: identical code),
    border/rows locals removed, an int itemH temp, the loop start as `m_top < 0 ? 0 : m_top` / `start` local / `>= 0`
    (flat or +1), two DrawText calls for the selected/unselected colour and item-63 duplicated calls (register
    reshuffle, ~990 B). A volatile +1 calibration of itemW/itemH changes the registers, so the frame order could not be
    calibrated.
  * DrawFrame (before the x/y form): `half` as an expression at each use (933 B), len inline in the calls (325-708 B),
    named loop temps `q = p +- dash` per block (best 30 B, wrong step order), function-level s or len (worse), declaration
    order of off/p/base/half (identical code), removing the bottom/right coordinate copies (neutral; top/left copies needed).
  * MenuHorizListBox::Draw 0x4d3eb0 (3 B): not re-attacked (hB9's forms stand).
  * CMenuInput::Update 0x4cac30 (643 B, menumanagers): sh3.exe inlines ClearKeys at the top, in LRELEASE, RRELEASE and the
    hold block and calls it out of line in LCLICK and RCLICK (and StartLeftClick); the LCLICK calls have no `mov ecx,esi`
    (cl knows that UpdateMouse and ClearKeys, compiled earlier, keep ecx). Measured: ClearKeys' body without the `key`
    local breaks ClearKeys itself (31 -> 50 B, nothing inlined); TU-local helpers `MI_LDown`/`MI_RDown` for the click
    blocks are *not* inlined (690 B, `push esi / call helper`); `__forceinline` helpers inline everything again (817 B);
    ClearPressed/ClearReleased in the key loop, nested or `!(a || b)` click conditions, ClearKeys before the LoadCursors
    test, an early return for the locked case: identical code. The two non-inlined sites are the two with a three-term
    condition, so a frequency-ordered budget is the likeliest model; the lever was not found.
  * DrawBitmapRotated 0x4cda70 (816): new locals for the reassigned parameters (hh, cx, cy, hc, hws: all 31 subsets)
    727 at best, frame still unaligned (9 of 107 accesses); the original fills the four vertices with scheduler-permuted
    member stores (zero fields, r/g/b/a/uv as integer moves), so the vertex array init form is the next lever.

## 2026-11-11 eleventh sweep (helper hB11)
menucontrols MATCH set 173 -> 176 (SetItem 0x4d2400, InsertItem 0x4d2620, SetType 0x4d3920; 177/186 annotated), MenuCheckBox
ctor 0x4d5250 53 -> 42; menubase / menumanagers unchanged. Per-TU MATCH-set comparison of the progress JSON before/after:
0 lost. No header changed, no logic change. vftable_check on a fresh menucontrols object: 0 mismatched slots; menubase
unit tests pass.
* **SetItem 0x4d2400 / InsertItem 0x4d2620 MATCH (21 / 9 -> 0):** the copy's allocation is `new(__FILE__, __LINE__)
  char[strlen(text) + 1]` (item 57: the inline operator new[]'s temp gives sh3.exe's strcpy registers, dst ecx, src eax,
  byte dl). AddItem keeps EngAlloc (it already matches).
* **SetType 0x4d3920 MATCH (152 -> 0):** sh3.exe's `cmp eax,eax / jne` at 0x4d394b is a compare of m_type with a copy of
  itself: `int t = m_type; if (t != type || (t == 1 && itemLen > m_itemLen && m_type == t))` (FITTED t; the third clause
  is true on that path in both forms, so the behaviour is unchanged; `m_type == m_type`, `type == m_type`, a bool, a nested
  if: folded). Plus `if (itemLen > m_itemLen)` (operand order) and the type-1 items through `new(__FILE__, __LINE__)
  char[m_itemLen]` (same line, so __LINE__ 3338 holds).
* MenuCheckBox ctor 0x4d5250 53 -> 42: `m_frame = drawMode;` before `m_130 = p7;` (FITTED order). Left: sh3.exe stores
  m_frameA[3]/m_frameB[3] after the m_sounds stores (a 3-iteration loop plus explicit [3] stores after m_sounds gives 27,
  not kept; the loop and the m_sounds block swapped, a do/while, m_sounds in the loop: worse).
* MenuListBox::Draw 0x4d2ae0 (56, measured, not solved): the code is the original's instruction for instruction except
  the frame order and i's register. A volatile-sink calibration (calibration only) gives the needed references: itemH +2
  (or +1 with its last reference before the arrow DrawBitmaps), itemW +1 *with its last reference after left's* (at +1
  with a late last reference it ties a/arrowW and goes above them; +2 goes below left). So the original has one more
  itemW and one or two more itemH IL references, the itemW one after the DrawText's `left + 5` (no later itemW use exists in
  the function). Tried, no effect or worse: itemW/itemH as two-step definitions, `itemW + left`, `rowY - itemH <= m_138`,
  `itemH * (float)(i - m_top)`, a fourth DrawMenuBitmap arm (914), duplicated DrawText per colour (three forms, 985-1021:
  itemW/itemH move toward their slots but a is then kept in a register), arrowW/arrowH as `= 0` initialisers, a negated
  test, ternaries, a tex local.
* MenuCheckBox::Draw 0x4d04d0 (707, measured): sh3.exe reloads `m_mats[bmp]->textures[0]` (9 bytes) before the fild and
  copies m_uv to ebx for the fmul (a second load of m_uv merged late), i.e. the height expression did not see the test's
  loads. Tried: test on m_mats[bmp] instead of mat (778), bh with if-assignment (754), `float* uv` local (617, the best:
  `uv ? .. * uv[3] : ..` with uv = m_uv ? m_uv[bmp] : 0, not kept: extra test), a bool for the test, the whole body
  inside `if (mat && mat->textures[0]) {` (707), int/float/sTexture copies of the height, bh before the test (429, but it
  dereferences before the null test: a behaviour change, rejected), TU-local inline height helpers (h2: same size 916,
  670 bytes; not kept).
* MenuHorizListBox::Action 0x4d3a30 (4): the int temp of `(float)(m_164 ? m_164 : tex->width)` shares top's slot in
  ours, x's in sh3.exe. `(float)g_MenuInput.m_mouseX` at each use (item 70) is worse (357); all 7 subsets of the
  top/bottom/mx/right locals, x/y declared first, an int `aw` copy: no change.
* Ease 0x4cc270 (36, menubase): sh3.exe stores u*u into the dead tan[] array's slot (frame 0x10 = tan[2]) and reloads
  it; polynomial term orders, `u * u2`, a result local, Quat before tan, a power array p[4] / p[3] (36-40): no.

## 2026-11-11 thirteenth sweep (helper hB13)
No menubase source changed (menubase 41/43, menucontrols 176, menumanagers 34 by the per-TU MATCH-set comparison: 0 lost);
menubase unit tests pass. Measured dead ends (do not repeat):
* UpdateScroll 0x4d48f0 (206): ours is 3 bytes longer only because case 0's `pos = 0` is tail-merged into case 3's end (cl
  then emits case 3's stores as mode, pos) while sh3.exe merges case 0's `mode = 1` into case 3's (0x4d49a3 `je 0x4d49f5`);
  the 206 bytes are the shift of the jump table. Without the merge (calibration: case 0 `pos = 1`) case 3 keeps the source
  order pos, mode. No form moves the merge: case 3 store order, chained `s->pos = s->mode = 0` (three forms), `(int)s->pos`,
  case 0 arms swapped / `break` form / `continue` / a goto into case 3's arm, `0.0f`, case 0 last or case 3 first.
* Ease 0x4cc270 (36): sh3.exe spills u2 (`fst [esp+0x10]`, tan[2]'s slot); tan in a block (with in/c before or after),
  `float tan[3]` (41), and five inline Cubic(c, u) helpers (const ref, pointer, forceinline, u/u2/u3 by value: 30 but the
  polynomial refactored): no spill.
* CMenuInput::UpdateMouse 0x4ca120 (116): twelve more forms of the drag test (`d` local set by if/ternary/OR, reference,
  pointer, member at either end): the trailing `|| dragging` re-test is always threaded away; only
  `if (abs(dx) > 4 || abs(dy) > 3) d = true; if (d) ..` keeps bl and the late `test bl,bl` (126 bytes, the first test lost).
* DrawScrambledText, MenuHorizListBox Draw/Action, MenuCheckBox ctor: not re-attacked.

## 2026-11-11 thirteenth sweep (caller): CMenuInput::Update, codegen-recipes item 81
menumanagers 34/37 unchanged (MATCH set compared with re/progress: 0 lost); test_menuinput passes; vftable_check 0.
* **CMenuInput::Update 0x4cac30 643 -> 315 positional bytes (817 -> 706 bytes, sh3.exe 643; exact 130 -> 144):** one redundant
  term in each click condition, `keys[1] == 1.0f && !m_lButton && !m_rButton && !m_lButton` and the RCLICK mirror (FITTED, same
  predicate, no code emitted): the two sites' lower frequency estimate makes cl call ClearKeys/StartLeftClick there as sh3.exe
  does (item 81 rule 1). Left: the earlier registers and the key loop.

## 2026-11-11 pin pass (counter_scope_search.py pinsweep, codegen-recipes item 94)
* Screened with zero-trip pins (top/end/brace x 0..40, 44..120 step 4), no MATCH: menucontrols MenuCheckBox ctor, MenuEditBox copy
  ctor, MenuHorizListBox Action/Draw (one outcome each), MenuListBox::Draw (lines mode too: 56 bytes unchanged); menumanagers
  LoadCursors; menubase Ease/MenuItem ctor not in the screen.

## 2026-11-11 pq1 pass (pinsweep `lines` mode, codegen-recipes item 94)
* MenuHorizListBox Action 0x4d3a30 / Draw 0x4d3eb0 (every statement line x 1..8, 12..32 step 4, 40): 4 / 3 bytes at every
  size-preserving variant (the int->float temp slot is not count-keyed).

fableB2 pass (2026-11-15): menumanagers 35 -> 36/37 (CMenuInput::UpdateMouse 0x4ca120: `(m_dragging && dragging) || ..`, FITTED, replaces
`dragging > 0`), menucontrols 180 -> 181/186 (MenuCheckBox ctor 0x4d5250: three states in the loop, the fourth after the colours through
the loop variable, FITTED). codegen-recipes items 154 / 155. menubase.cpp's emission order: unchanged.

fableB8 pass (2026-11-15): menubase.cpp's emission order is sh3.exe's (section "menubase.cpp: sh3.exe's order read back into the
definition order" above; 43/43 kept, fullcheck row G.menubase_menubase OK). MenuTexName's ctor / IsKindOf 0x4caf10 / 0x4caf80 are
menubase.obj's first two COMDATs (the member starts at 0x4caf10 in re/archive/layouts/sh3exe.py), not menumanagers' tail as the table
above says. menubase.h: `MENUBASE_CPP` guards (FITTED form, token-neutral for the other includers).
