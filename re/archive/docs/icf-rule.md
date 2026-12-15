# link 7.10 ICF survivors: the rule, what it means for sh3.exe, and how to get past it (fableL23, 2026-11-18)

The mechanics of link 7.10.3077's identical-COMDAT folding are in `link710-icf.md` (model `tools/linkicf.py`,
replayed against 130 synthetic links and against the real sort array of the exact-array link). This page adds what
the rule implies for a link of sh3.exe from whole objects: why every promotion flips fold groups, what the 13 pinned
groups are, and two measured ways to steer the survivors. All measurements: objects compiled 2026-11-18 04:10 ..
04:42 into a private tree and frozen from then on (the applied device was searched and verified again on objects
compiled from the final tree), real links with the unmodified link.exe.

## 1. The rule in one paragraph

link puts every code COMDAT of the image into one array per section name (`.text`, `.text$x`), in contribution
order (objects in load order, sections in section-table order, a COMDAT name once, at its first definition),
**including the sections /OPT:REF discards**. It sorts the array with msvcr71's `qsort` (unstable: median of three,
pivot in the middle, selection sort below 9 elements) by the key **(relocation count, size)** and then walks each
run of equal keys in sorted order: a live node folds every later live node of the run that is equal to it. **The
survivor of a fold group is its live copy that stands first in the sorted array.** The sort and the walk are repeated
(two outer passes, up to two inner passes per bucket; the array is never reset: the exact-array link sorts `.text`
four times and `.text$x` twice and makes 530 folds).

What the choice does **not** depend on (controlled synthetic links, 4 objects, 360 nodes, 4 keys, 9 fold groups;
`fableL23/exp1.py`, three seeds; every variant: real link == model):

| varied | result |
|---|---|
| every symbol renamed (reverse alphabetical order) | same survivors by position |
| COMDAT selection type 1 / 3 / 4 instead of 2 | same survivors |
| the external symbols written in shuffled order (sections kept) | same survivors: the **section table** is the order, not the symbol table |
| the objects in reverse command-line order | 9, 8 and 9 of 9 groups get another survivor (the model with that order is exact) |
| two sections of **equal key** of one object exchange their slots (3 pairs per seed) | the two exchange their roles; every other slot keeps its survivor slot |

So the key is neither the input order ("first object wins": in the exact-array link the survivor is the earlier
object's copy in 21 groups and the later one's in 27, fableL1) nor a name, a hash or an address. It is the position
the unstable sort gives a node, and that is a function of **the whole key sequence of the array**.

## 2. Two consequences that decide everything else

**(a) The sort sees keys only.** The permutation each sort applies is fixed by the sequence of keys; node contents
never enter a comparison. Exchanging two nodes of equal key therefore exchanges exactly those two in every later
order (measured above). This is the only change to the array that has no side effect.

**(b) Any change of the key sequence redraws every group.** Equal keys travel together through the partitions, and
what order they come out in depends on how many larger / smaller keys stand on which side of each pivot, and on
which element sits at the first, middle and last index of every sub-array. One node more or less shifts all of
that. For a group with *n* live copies a redraw keeps the survivor with probability about 1/*n*.

**(c) The link command leaves no freedom.** The array order is the contribution order, and the image pins that:
the objects' load order is the address order of their code (pieces E, G, A, B, the CRT / ATL members of round 1,
then piece C), and inside an object the kept sections' order is their address order. Linking the same objects
from libraries or from the command line changes the load order only where the image would show it. What the
image does not pin is the place of the sections that leave no bytes: the discarded ones (and the folded-away
copies). That is the only input left, and it is where sections 4 and 5 work.

## 3. The 13 pinned groups of the default build

The default hybrid link's `.text` array has 641 nodes (the 37 full members' COMDATs, the blobs' carves and dead
stubs, the CRT / ATL members): the model reproduces the link's 13 groups and survivors exactly.

| tag (`run_members.py`) | key (relocs, bytes) | survivor = sh3.exe's copy | folded copies (object) |
|---|---|---|---|
| OnClose | (0, 1) | 0x4c4d80, carve in the MisNet blob (`MenuGroup::OnClose`) | `IgnoreMessage` (Main.obj, static) |
| GetFont | (0, 3) | `$icf_4af2b0`, carve in the ListModelCtl blob | `MenuText::GetFont` (Game blob COMDAT) |
| SetFont | (0, 3) | `$icf_516bd0`, carve in the AI_SM_Actions blob | `MenuText::SetFont` (Game blob COMDAT) |
| GetClassID | (0, 4) | `$icf_4b7940`, carve in the Logging blob | `CReplayEntry::GetClassID` (PageReplay) |
| IsKindOf | (1, 33) | `$icf_456ee0`, carve in the PageUboat blob | `CReplayEntry::IsKindOf` (PageReplay) |
| MUList | (0, 25) | `??1CReplayList` (PageReplay, full member) | `??1CMissionUnitList` (PageSingleMission) |
| ActionNL | (1, 5) | `CPageNetLogin::Action` (PageNetLogin, full member) | `Action` of PageCredits, PageNetFinal |
| Action | (1, 17) | `$icf_476980`, carve in the PageMissionOrder blob | `Action` of PageBinocular, PageGuiReplay, PageNetGameSettings |
| Draw | (1, 17) | `$icf_47fab0`, carve in the PageTDC blob | `Draw` of PageGuiReplay, PageSpectator |
| Refresh48f | (1, 26) | `$icf_48f060`, carve in the PageNetClassament blob | `Refresh` of PageNetMissionSettings |
| RefreshSM | (1, 26) | `CPageSettingsMenu::Refresh` (full member) | `Refresh` of PageSetPlayerName, PageVideosettings |
| Refresh478 | (2, 49) | `$icf_478a60`, carve in the Page37mmGun blob | `Refresh` of Page20mmGun, PageDeckgun |
| merr | (0, 3) | `__matherr` / `__setargv` (msvcrt: one address) | the other of the two |

**Why the default build has them right.** Not by construction: the member set was grown by searching for sets whose
array happens to sort every group right (handovers 2026-11-11 .. 13, 128,000 sets in fableC3). With 8 groups of two
live copies, 4 of three and 1 of four, a blind draw has all 13 right once in 2^8 * 3^4 * 4 = **82,944**.

**Why every promotion flips.** A promoted member adds its nodes (CampaignRadioMessages 37, Sensors 19, Locations
102) to the array: a redraw. Expected flips: 8 * 1/2 + 4 * 2/3 + 3/4 = **7.4 of 13**. fableL22's table (5, 6, 6, 8,
8, 8, 8, 8, 9, 9, 9, 10, 10) is that distribution; nothing in it is a property of the promoted object. Check: the
model run on the array of the real promoted link names exactly the flipped tags the link shows, in all five links
of this pass (CampaignRadioMessages: SetFont, Draw, Action, RefreshSM, IsKindOf; Locations: GetFont, Draw, Action,
Refresh48f, ActionNL, MUList; Sensors: OnClose, SetFont, Draw, Action, Refresh478, ActionNL, RefreshSM, IsKindOf;
Sensors + WaterObject + Env: OnClose, GetFont, Action, Refresh48f; Sensors + WaterObject: Draw, Action,
Refresh48f, ActionNL, RefreshSM, GetClassID). The offline replacement model (`icf_promote.promote`, no link, no
carve changes) gives the right count class (6 .. 11 for the 14 candidates of fableL22's table) and not always the
same tags.

## 4. The exact array (every object whole)

`fullarray.py` on the frozen objects: 5,980 nodes (5,947 `.text`, 2,033 distinct keys, 1,479 nodes with a key of
their own), 1,737 discarded; 139 fold groups in the model, all 139 with the link's survivor; 669 live copies in
them. Against sh3.exe: **35 ok, 62 race, 34 twin, 7 unknown, 1 library**. The survivors carry
sum(log2(live copies)) = **241 bits**; a blind draw scores 47.2.

* **The side-effect-free lever (2a) is almost empty.** Asking, per object and key, for an assignment of the free
  nodes (discarded, or folded away in sh3.exe) to the free slots of that key that puts sh3.exe's survivor first
  (`fableL23/icf_slots.py`, exact matching per pool): 7 of the 96 wrong groups come right, 269 constrained copies
  have no slot. Reason: 284 of the 669 group members are the only free node of their key in their object (a
  template member of 1,290 bytes with 29 relocations exists once per page object); there is nothing to exchange
  them with.
* **Therefore the survivors of a link from whole objects are right only when the key sequence is right**: every
  object's COMDAT list, live and dead, in emission order, with sh3.exe's sizes (fableL1's "checksum"). The 241
  bits verify an exact array; they cannot be approached group by group, because no partial state of the array
  has partially right survivors.
* **They can be steered, though, by a fit** (section 5): the order of the 1,603 discarded `.text` nodes inside
  their own objects redraws the survivors, and a redraw that does not lose is kept. See 5.3 for how far that
  went on the exact array.

## 5. Steering (FITTED devices; 5.2 is applied, the rest measured only)

What the image does not show is where an object's **discarded** COMDATs stood (and, in the hybrid build, what
the blobs' objects discarded). Both are free inputs of the sort.

### 5.1 The order of a member's own discarded COMDATs (`tools/icf_steer.py`)

A permutation of a compiled object's section headers among their own slots (the MisNet device,
`tools/permsec.py`), restricted to moving discarded code COMDATs: the kept sections keep their relative order, so
no byte of the member's code moves. Two rules of link's found on the way:
* a function's `.debug$F` (FPO record, an associative COMDAT, one per function) must travel with it, and no
  associative section (`.debug$F`, `.xdata$x`, `.text$x`) may stand in front of the section it belongs to
  (**LNK1243** "COMDAT section 0x1B associated with following section 0x58" otherwise);
* thunks have no `.debug$F`, which is why the MisNet device never met this.

Search: take one discarded node out, put it back elsewhere in the member, keep the step when the number of wrong
groups (the 13, plus new groups judged by report address as `run_members.py` does) does not rise.

| promoted (on the 37) | flipped before | model search | real link with the permuted objects |
|---|---|---|---|
| Locations (43 discarded nodes) | 6, 1,101,549 bytes | 0 wrong after 1,812 evaluations (seed 4; seeds 2, 3, 5, 6 end at 1 wrong in 2,500) | **13 groups, 0 flipped**, 114,027 bytes (what is left is Locations' own: 648 IAT slots, `.data`, its `std::map` folds) |
| Sensors + WaterObject + Env (20) | 4, 1,096,757 bytes | 0 wrong after 196 evaluations (seed 3) | **13 groups, 0 flipped**, 5,821 bytes: the IAT is the base's 50 slots; 4,590 bytes of `.rdata` from Env's range to the end of piece C (a shift that starts in Env's range), 274 of `.text` operands that follow it |
| CampaignRadioMessages (17) | 5, 1,043,236 bytes | not solved: 5 seeds * 2,500 end at 1 wrong (SetFont, three times) or 2 | - |
| Sensors + WaterObject (10) | 6, 785,944 bytes | not solved: 6 seeds * 1,500 end at 2 or 3 wrong; with Gui_Dials' and MenuUtils' 18 nodes added, at 1 wrong (ActionNL, four times) | - |

So the lever works when the promoted objects bring enough discarded nodes (20 and 43 here; 10 and 17 were not
enough for this search), and single groups can stay out of reach of nodes that all sit in one place of the
array (SetFont's two copies are in the first object of piece G and in piece B; ActionNL's three in pages).
It is the only lever left when no blob remains.

### 5.2 Dead nodes hosted in blobs (the layout's `FITTED_ICF_NODES`, retired 2026-11-11, still in the code)

`FITTED_ICF_NODES = {member: [(host blob, size, relocation count)]}` puts dead nodes in front of a blob's own
COMDATs. The compiled objects stay untouched. Search (`fableL23/steer_blob.py`): K nodes, each (host of five,
size 1..120, 0..2 relocations); a step redraws one node.

| promoted (on the 37) | model search | real link (`run_members.py` on the layout text with only that dict replaced) |
|---|---|---|
| Sensors + WaterObject | 8 nodes, 0 wrong after 1,145 evaluations | **951 bytes, 13 groups, 0 flipped** (39 full members; byte-for-byte the default build's residue: `.text` 819, `.rdata` 132, 50 IAT slots) |

The eight: `('G.SH3_Game', 13, 2)`, `('G.SH3_Pages_PageNetLobby', 82, 1)`, `(.., 118, 1)`, `(.., 119, 1)`,
`('G.Mission_MisNet', 14, 1)`, `(.., 82, 0)`, `(.., 104, 1)`, `('B.sh3commands_SH3Commands', 53, 0)`. They are one
of very many solutions and say nothing about the original.

**Applied (the user's decision, 2026-11-18):** these eight are the layout's `FITTED_ICF_NODES`, Sensors and
WaterObject are default full members (37 -> 39), the search is `icf_steer.py BUILD - --nodes K --hosts ..`, and
`tests/test_relink_sh3exe.py` holds the array's fingerprint (`FITTED_ICF_ARRAY`,
`test_fitted_icf_nodes_match_the_array`) beside the survivors test. The regeneration steps stand in the layout
above the dict. The search on objects of the final tree found the same eight nodes after the same 1,145
evaluations. After the bulk trial (5.6) the default set has 52 members and eight other nodes (every set needs
its own): `G.SH3_Game` (64, 0), (73, 1), (108, 2); `G.SH3_Pages_PageNetLobby` (42, 1), (91, 0);
`G.Mission_MisNet` (40, 0); `A.game_scene` (102, 0); `B.sh3commands_SH3Commands` (96, 1).

### 5.3 The exact array steered by dead-node order

`fableL23/steer_full.py`: one discarded `.text` node moved inside its object per step (mostly by one to three
places), LNK1243 states refused, `.text$x` nodes and MisNet left alone; 110 objects have 1,603 such nodes.

| | ok | race | twin | unknown / library |
|---|---|---|---|---|
| the objects as compiled | 35 | 62 | 34 | 7 / 1 |
| after 3,270 evaluations (17 minutes; no gain in the next 10, stopped) | **83** | 30 | 18 | 7 / 1 |
| + the equal-key exchanges of section 4 on that state (model only) | 85 | | | |
| or 9 more minutes of the walk from that state (1,802 evaluations, another seed; model only) | 85 | 29 | 17 | 7 / 1 |

**Real link of the steered state** (102 objects with permuted headers, 1,749 node slots holding another node;
`fullarray.py` on frozen objects): the link accepts every object, the model's survivors are the link's in all
139 groups, the verdicts are the predicted 83 / 30 / 18, and `fullarray_report.py` counts 34 fold-survivor
differences instead of 71. So the lever works at full scale and the model stays exact under it; the walk is a
blind one over 241 bits, fast at first (96 -> 48 wrong in 17 minutes) and then slow. Reaching 0 needs a better
search than this one (not done), or the exact array.

A trap met here: `fullarray.py` loads the layout, and the layout compiles every TU into BUILDTUS_OUT: a first
run silently replaced the permuted objects by fresh ones. Trial objects need the frozen harness
(`run_members_frozen.py`'s `compile_one` replacement; `fableL23/fah.py` did the same for `fullarray.py`).

### 5.4 What a steering device is, honestly

* It is a **fit**. For the default build it encodes 16.3 bits (which copy survives in 13 groups); it has
  astronomically many solutions and none is evidence about the original objects. It must be marked FITTED and
  listed like the pinned devices.
* It is **not stable**: any change of the key sequence (a member added, a function of a full member changing
  size, a dead COMDAT more or less in a full member) redraws all groups and needs a new search (about a minute
  in the model, then one link). That is the same fragility the default build has today without it (fableL22:
  MenuUtils' `<math.h>` form waits because it flips IsKindOf and MUList), with a repair tool instead of a wall.
* It does not replace the exact array. It makes a candidate member's **own** residue visible (5.1: Env's
  `.rdata`, Locations' data) instead of a megabyte of survivor noise, and it lets clean members be promoted.

### 5.5 A third form, not built: the survivor table

A device that does not depend on the sort at all: in the linked copy of an object, give every copy that sh3.exe
folds away an unreferenced private name (it then stays in the array as a discarded node: the key sequence is
unchanged) and resolve its real name to the survivor (the object's relocations retargeted to an undefined
external; a weak alias for references from other objects, as `fullarray.py`'s filler does). No race is left,
so nothing has to be searched or re-searched; the table (group -> surviving address) is read from the image
once. It changes more of the object than a header permutation, and a COMDAT name several objects define needs
the treatment in each of them. Worth building only if steering by search becomes a burden.

### 5.6 Bulk trial on the 39-member default (fresh objects of the final tree, frozen; private copies)

Each set: linked without nodes, steered in the model (`icf_steer.py --nodes 8`, 8 seeds * 3,000), relinked with
its nodes.

| set | fold groups / bits | search | steered real link |
|---|---|---|---|
| all 67 candidates without a finding in the exact array | - | - | does not link: `font` (the `GetTextWidth` alias name), `MisUnits` (a blob label `d_52a0cc` scene refers to) |
| 65 | 47 | - | two groups have no acceptable survivor: `??_G` of InOutCmd / MisCmd / menubase's `MenuTimerController` (sh3.exe's copy 0x517570 is blob code without a carve), `??_GMenuGroup` of PageMessage / PageStatus (home: GroupComStatus) |
| 60 (those five dropped) | 45 / 72.7 | 29 -> 15 wrong in 5,000 evaluations (16 nodes): not solved | - |
| 20 that add one group each | 19 / 28.4 | 13 -> 3 or 4 wrong, 8 seeds: not solved | - |
| the 20 that take part in no fold group | 13 / 16.3 | solved (seed 2, 910 evaluations) | 13 groups, 0 flipped, 71,308 bytes: imports 58 slots by name (50 in the default), `.rdata` shifted |
| 16 of them (without PageComMain, PageLoading, MisUnitsConfig, Env: `.rdata` events in `fullarray_rdata.py`) | 13 | solved (seed 8, 240) | 0 flipped, 64,954 bytes: imports 50 by name; `.rdata` +100 at MapQuad (the map colours NavMap's blob still holds), -16 at ContactSettings, -8 at SH3Commands (the map's `d_<va>` labels) |
| **13** (without those three) | 13 | solved (seed 1, 1,125) | **951 bytes, 13 groups, 0 flipped**, no shift: PageCareer, PageCareerMenu, PageFinal, PageRecognitionManual, MenuCtlFactory, Menu, GunSightNames, PeriscopeView, PlatformsInfo, MisEvTrigObj, MisTDC, ConfigureMan, TerrainMaps |

The 13 are applied (39 -> 52 members; the real default relink on the layout itself: 951 / 13 / 0; without the
nodes 1,064,550 bytes and 7 flipped groups). The candidates left out, with what each needs, are listed in the
fableL23 handover of `sh3exe-link.md` (5a).

What this shows: (i) the search of 5.2 is reliable at 16 bits and fails at 28; members that add fold groups
need a better search (or carves that take the group out of the race); (ii) with the folds steered, a
candidate's own hybrid residue is small and readable: a `.rdata` shift names its member in the map; (iii) the
import order is not the blocker for these members (8 name slots among 20 members, 0 among the 16).

## 6. Plan

1. **Hybrid build, now:** `FITTED_ICF_NODES` is in use again (the user's decision), generated by
   `icf_steer.py` and re-searched on every member-set change (5.2); Sensors + WaterObject are members. Next:
   staged trials (candidates that add no fold group first: the group count stays 13 and the search stays at
   about a thousand evaluations; 60 candidates at once make 45 groups / 72.7 bits, which this search does not
   solve: 29 -> 15 wrong in 5,000 evaluations), steered, the ones with a residue of their own dropped (69
   non-member library objects have no finding of their own in the exact array's checklist, which does not
   look at `.rdata`: Env is one of them) turn the member list from 37 towards
   the objects that are really exact, and each remaining candidate shows its own residue.
2. **While blobs shrink:** when too few blobs are left to host nodes, switch to 5.1 (dead-node order in the
   members, the `FULL_SECTION_ORDER` class of device) for the steering.
3. **The end state** (no blob): either the array is exact, which the 241 bits then prove at once, or one FITTED
   order / survivor table carries the difference. Everything deterministic on the way (emission order, DIFF
   sizes, first definers, the import load order, `.rdata`) is unchanged work and does not wait for this.

## 7. Tools of this pass

* `tools/icf_steer.py BUILD - --nodes K --hosts BLOBS`: 5.2, the generator of the layout's device;
  `BUILD --fingerprint`: the array fingerprint the layout records.
* `tools/icf_steer.py BUILD MEMBERS [--ranges fa/orig.json] [--explain] [--seeds K] [--apply TUS_COPY]`: 5.1
  (study mode, wired into nothing).
* `tools/run_members_frozen.py OUT EXTRA`: `run_members.py` on a frozen private object tree (no compile).
* Scratch scripts of the pass (deleted with the scratch directory; the handover lists what each did):
  `exp1.py` (section 1), `icf_slots.py` (section 4), `steer_blob.py` (5.2), `steer_full.py` (5.3).
