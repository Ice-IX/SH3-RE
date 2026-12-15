# The IL oracle: editing c2's IL, or one decision, under the debugger (cl 13.10.3077)

Research prototype, 2026-11-14. Tools: `re/experiments/c2probe/ilpatch.py` (one run: stop, edit, continue, score)
and `ilsearch.py` (single and paired edits ranked by score). Both run the unmodified cl.exe / c2.dll from E:\tools\vc71
under `c2dbg.py`. Edits are writes into the debugged process only. Static reading was done with REA on a copy of
c2.dll. Background reading: `c2-internals.md` (local allocator, colourer, where temps come from).

## Summary

* **The IL can be read and edited at five stops** of the per-function pass driver (section "IL format"). At every stop
  the IL is one linked list at func+0x94. **A no-op run reproduces the plain object byte for byte** (`--check`).
* **Forcing one decision is the cheap first test**, and it settled all three targets. You override one choice
  (RegForTemp's round-robin cursor or the colourer's register) and let c2 finish:
  * **WaterObject SetupShaders 0x5022c0: MATCH (1040 bytes, raw 0) with one forced decision.** That decision is the
    cursor standing at edx (not eax) at the m_foam->m_14 temp t549. The function is one rotation step from matching.
  * **CGame::Activate 0x409330: all 41 instructions identical** with one forced decision (cursor at eax at the
    KillTimer hWnd load t183). The IL edits `cand:183` (hWnd load an optimizer temp) and `cand:184` (vtable load an
    optimizer temp) give the same result, so c2 itself confirms mechanisms 1 and 2 of c2-internals.md. **One byte
    stays:** the first `je` lands on the far epilogue copy (disp 0x54) where sh3.exe lands on the near one (0x18). This
    is a separate branch-target mechanism (below).
  * **CAttackTask::Attack 0x4c2440: MATCH (760 bytes, raw 0) with four forced decisions:** `adv:409 adv:406 adv:398
    col:3:edx`. Three of them are rotation picks that emit nothing; the fourth puts case 0's `handler` local in edx.
    adv:398 and col:3:edx together have exactly the effect of one change: the handler load is a rotation temp, not a
    colourer variable. So the original has **two extra invisible rotation picks** (one before each arm of case 2), and
    the handler load as a tree temp. Earlier we read the extra picks as "both m_n08 webs are rotation temps". **The IL
    level refutes that reading:** a tree temp cannot live across the `je` between the two compares. c2 marks every
    scratch register as interfering and stops with an ICE, both in the real TU and in a 7-line repro.
* **Cost:** 0.5-2 s per edited compile for these TUs. A single-edit search over about 40 candidates takes about 40 s
  with 2 jobs; a pair search over the best 12 takes about 2 min.
* **Recommendation:** run `ilsearch.py --kinds adv,cur` (forced decisions, greedy, then pairs) over every remaining
  register-rotation and colourer DIFF. It sorts each function into "k ties from matching" (and names where they are)
  or "no forced decision helps", which is a different mechanism. Use IL edits on one representative per group only.

## IL format (as far as needed for editing)

**Stops** (`--stop`, all inside 0x107afff0..0x107b0039; esi = function object; the function is selected by its
decorated name at `*(*[0x108a9128]+4)`):

| stop | address | IL state |
|---|---|---|
| `opt` | 0x107affff | before the global optimizer 0x1075f923: c1's IL (generic opcodes 0x260 push-arg, 0x263 store, 0x278 address, 0x288 compare, 0x290 call, 0x291 jcc, 0x292 jmp), all temps tree temps |
| `lower` | 0x107b000e | after value numbering + localize, before lowering 0x10770532: optimizer temps (`!` in the dump) exist; branches are already threaded |
| `c937` | 0x107b0029 | after lowering (x86 opcodes, push/call sequences), before 0x1077c937 |
| `col` | 0x107b0030 | before the colourer 0x1077c08e (the default) |
| `local` | 0x107b0037 | after both global allocators (x87 included), before the local rewrite 0x10774f92 |

**Instruction** (one list from func+0x94 via +0 next; +0x10 prev): +4 opcode, +8 kind byte (0x0d plain, 0x0f call,
0x12 branch, 0x15 entry, 0x1a block marker with its block record at +0x18, 0x1b/0x17/0x18/0x19 other pseudo
instructions), +9 bit 0 set for real instructions (the rewrite loop tests it), +0x14 block number (word), +0x28 source
operand list, +0x2c destination operand list.

**Operand** (+0 next): +8 kind byte. 1 is a temp or register, 2 a variable (same layout), 4 a label (+0x18 = label
record, its number at +0x28), 6 memory (+0x30 disp, +0x34 base operand, +0x38 index operand), 7 an immediate,
0xb/0xc call pseudo operands. +0x14 flags (0x1000 last use). +0x18 the IL symbol, +0x1c the location.

**Symbol** (0x60 bytes, in the chunk list at [0x108a79c0]: +0 next, +4 end, records from +0xc): +4 kind (3 temp,
4/5 local/param, ...), +8 canonical self pointer, +0x14 defining instruction (tree temp) or 0 (optimizer temp), +0x1c
number, +0x20 size, +0x30 preference / colour info, +0x34 colourer info record.

**What makes a temp a colourer candidate.** Clearing +0x14 alone is not enough: c2 then stops with an ICE in the
local pass (main.c line 148). Every operand of an unallocated variable has location +0x1c = the static placeholder
symbol **0x108a92e4**, and a tree temp's operands locate at the temp itself. `cand:N` and `tree:N` rewrite both
fields. With that, cand:183 and cand:184 at the `col` stop give proper colourer nodes (NEW n8 #183, PICK eax), and the
temp no longer goes through RegForTemp.

**Limits found:**
* A tree temp with a use across a block boundary gets every scratch register as interference (`intf eax,ecx,edx`),
  then `other` (edi), then an ICE. Tree temps are block-local by construction.
* A temp made after the `col` stop cannot be edited there. Example: SetupShaders' t549, the float copied through an
  integer register, which the x87 phase makes. Use forced decisions for those.
* Retargeting a branch to a label removed by jump threading (`lbl:`) ICEs. The block successor lists would also have
  to be rewritten, and this was not done.
* `split:N:I` gives the later webs of N a new symbol record outside c2's chunk pool. The colourer does not see it
  (ICE), so it is only usable together with `tree:` on the new record, and then it hits the first limit.

## Tools

`ilpatch.py --tu TU.cpp ADDR [--stop S] [--dump] [--rft] [--col] [--show] [--check] [--spec SPEC.py] EDIT..`
(or `SRC.cpp FUNCSUB` for a probe file):
* IL edits: `cand:N`, `tree:N`, `swap:I`, `del:I`, `mvafter:I:J`, `dupsrc:I:K`, `redir:I:K:N`, `redird:I:K:N`,
  `lbl:I:K:NUM`, `split:N:I[:NUM]`, raw `symw/symb/insw/insb`. Indices are taken from the `--dump` of that stop.
  `STOP@EDIT` applies an edit at another stop.
* Forced decisions:
  * `cur:T:REG[:NTH]`: the cursor stands at REG before temp T's pick.
  * `adv:T[:N]`: N invisible rotation picks before T.
  * `col:S:REG[:NTH]`: the colourer gives web NTH of symbol S register REG (ebx at 0x107834a4).
  * (fableX2, 2026-11-15) node forces: `ben:S:VAL[:NTH]` sets the benefit of the NTH popped node of symbol S (a value
    <= 0 leaves it uncoloured, > 0 colours a skipped one); `sben:S:VAL[:NTH]` the same at the short-web filter (keeps a
    one-use reload web: the `mov r,[mem]; cmp x,r` class); `pri:S:DELTA[:NTH]` adds to a first-round node's priority
    (pop order). Read with c2-internals.md "Benefit bookkeeping"; three MATCHes came from them (codegen-recipes item 177).
* `--rft` and `--col` print c2trace's and c2col's traces from the same run. `--spec` applies textual edits to the
  scratch copy only. Output line: `SCORE sym addr size exact n raw [MATCH]`, scored as tp.py does
  (`IL_RAWPOS=1` lists the differing bytes).

`nodesweep.py TU.cpp ADDR [--size N] [--kinds ben,pri,sben,zero] [--fix EDIT]` (fableX3, 2026-11-15): the node forces over every
popped colourer node, one compile at a time, `BETTER` lines as found. Run it before `ilsearch.py` on a callee-saved or
store-order tie: `ben:S:2` on a skipped node and `ben:S:-1` on a coloured one gave MATCH on PickBoatName and PageShell Action,
which the `adv` / `cur` / `col` searches had left as NONE. `c2ben.py` prints the benefit ledger of the node the sweep names;
`c2layout.py` shows the early block layout (codegen-recipes item 180).

`re/experiments/tieclass/ilv.py REAL.cpp ADDR SPEC.py [variant ..] [force ..] [--col] [--show]` (fableS13, 2026-11-17): the
oracle on VARIANT texts. SPEC.py is a tv.py spec (EDITS / VARIANTS, LF matched against the file's line endings); one
`ilpatch.py --spec` run and one SCORE line per variant. Use it when the applied text is not the one a force fits: CNetChat::Action
0x4af420 was no force from MATCH as written, and one (`pri:5:3`) with three statements of its join in source order; the window
`-11 .. -5` then named the source (codegen-recipes item 202). `TP_SIZE=N` when the report's size is short of sh3.exe's function
(a DIFF row's size is ours).

`use:B:REG` (fableX4, 2026-11-15) is a force on the save-placement pass: at 0x107955f1 it adds a callee-saved register to USE
of block B (block index in list order, as `c2save.py TU ADDR` prints it), i.e. "this block names REG when the saves are
placed". `use:10:esi` is MATCH on PageEffects OnEvent 0x46c160 (the `push esi` one block early). `c2save.py` shows the pass
itself: USE, NEED per round, the save / restore points and the blocks it makes (c2-internals.md "Save placement, traced").
A `push` / `pop` of a callee-saved register in another BLOCK than sh3.exe's is this pass, not the scheduler (which only
orders the push inside its block). (fableX5: the source for that verdict was two redundant `return false;`, codegen-recipes
item 184 A: a `return` of its own is a block the pass sees and the late merge removes.)

### Scheduler force (fableX5, 2026-11-15)

`sch:R:ORD:DELTA` is a force on the instruction scheduler: at the cycle loop's entry 0x107b5338 (eax = {first node, end
node}) it adds DELTA to the priority (+0x28, and the ready key +0x2c) of the DAG node with IL ordinal ORD (+0x36) in the
R-th scheduling region of the function. R and ORD are what `c2sched.py --tu TU --func SUB --nodes` prints (`REGION .. [R<n>]`,
`NODE #<ord>`). Priorities are `1024 x (height + successors) + 32768` for a memory read `+ 2^23` for a call-argument chain,
so +-2000 moves a node past its neighbours of the same height, +-300000 past everything but an argument chain.
`schsweep.py TU.cpp ADDR [--size N] [--fix EDIT].. [--deltas a,b] [--regions R,..]` runs `sch:R:ORD:+-300000` over every
node (one compile each) and prints the BETTER lines and the ranking.

* Sea `CSeaWaves::Gauss` 0x504800 (3 bytes): `sch:2:26:2000` (the `pop esi`) or `sch:2:10:-2000` (the op-269 copy of
  fastcos's result) is **MATCH**: one scheduling decision, as parB6 read it. No source form found (item 184 D).
* CrewAI `SelectAttackTarget` 0x4c4490 (14 bytes): **no single force** among 310. A force changes a priority, not a
  dependence: the two late stores have edges to the load they must follow in sh3.exe. Read the edges (`-> #n/latency`)
  before sweeping: an order that contradicts an edge is an IL-order fact, not a scheduling one.

A force only reorders nodes inside one region (one basic block, at most 81 nodes). What it says when it is MATCH: which
node issued in another cycle. Then look in the CYC lines for the node it competed with (same unit `u<n>`, same cycle) and
ask what would change either priority: height (the latency path to the block's end), the successor count, a memory operand,
or the node not existing (a float copy between two variables is an op-269 node on the integer unit).

`ilsearch.py TU.cpp ADDR [--kinds adv,cur,tree,cand] [--fix EDIT].. [--pairs N] [--spec SPEC.py]` makes the
candidates from one traced run (every RegForTemp temp; every colourer kind-3 node; every tree temp at `col`), runs
them 2 at a time (private IL_SCR per worker) and ranks them by raw bytes, then by exact instructions. Greedy use:
repeat with `--fix` set to the best edit so far.

## Results per target

### WaterObject SetupShaders 0x5022c0 (6 bytes) -> one decision
* `cur:549:edx` gives **MATCH**. RegForTemp picks before t549: t658 (op 0c2, the zero-extended `g_bUnderwater` for
  `c[6][3] = g_bUnderwater + 1.0f`) picks edx with ecx busy and moves the cursor to eax. sh3.exe needs the cursor at
  ecx or edx at t549, i.e. **t658 not a rotation pick** (a candidate, or a preference hit), **or t549 a candidate**
  (c2-internals' reading). Both give the same bytes.
* The IL edit `cand:549` is not possible at `col`: t549 does not exist yet; the x87 phase makes it.
* C++ tried on a copy, none matches: `int uw = g_bUnderwater` used by `spec` and by c[6][3] (-4 bytes, 40
  instructions differ); a `bool uw` local (identical to base, folded); `int` late (identical); `(int)` cast
  (identical); a float local (-3 bytes).
* Candidates to try next: a form where the c[6][3] conversion reads a value that is already in a register (a
  variable, so no new temp), without changing the `spec` ternary. For example, a second use of the zero-extended
  value in the same block.

### CGame::Activate 0x409330 (12 bytes) -> one decision + 1 independent byte
* **Resolved 2026-11-15 (fableA2, codegen-recipes item 150): MATCH from source.** The cursor verdict was a pick-order
  fact: RegForTemp follows the statement order, and sh3.exe's source has StartTimer in the second of three statements
  that each test `active` (`if (active && m_sound) ..; if (!active) StartTimer(); else if (m_66c) {..}`), laid out last.
  Mechanism (b) below is the same fact (the `je` goes to the epilogue copy of the last statement's arm). When a `cur:`
  verdict needs a rotation step that no temp supplies, compare the pick order with the layout order first.
* `cur:183:eax`, `col@cand:183` or `cand:184` each give 41/41 instructions. raw 1 stays at offset 0x29: the `je` of
  `if (m_66c)` jumps to the epilogue copy at the end of the function (ours) instead of the copy right after
  `m_66c = 0` (sh3.exe).
* IL history: at `opt` that jcc targets L11e9c, the block before the `return`. The optimizer threads it to the exit
  label L1422f, and emission then sends it to the last epilogue. sh3.exe's target is what an **un-threaded** branch
  would give (the `return` block's own epilogue copy). Pointing the branch back at L11e9c at `lower` needs CFG edits
  (ICE), so this is not proven.
* So Activate has two mechanisms: (a) one rotation temp fewer before the hWnd load (or a vtable/hWnd load that is
  an optimizer temp), (b) the branch-threading / exit-label choice.
* No C++ candidate was found for (a) (c2-internals' 30+ forms still stand). For (b), try forms where the `if (m_66c)`
  false edge reaches a statement that survives the optimizer's threading. Untested.

### CAttackTask::Attack 0x4c2440 (30 bytes) -> four decisions (MATCH)
* Greedy forced-decision search: base raw 30 -> `adv:409` -> `+adv:406` 23 -> `+adv:398` 2 -> `+col:3:edx`
  **MATCH**.
  * adv:409: one pick before arm 1 of case 2 (`[esi+10h]`, sh3.exe ecx).
  * adv:406: one pick between arm 1 and arm 2.
  * adv:398 + col:3:edx: case 0's `handler` (#3, kind-4 local, coloured eax) in edx, with the cursor one step on.
    This is exactly the handler load being a rotation tree temp (cursor edx -> edx, then eax for t398).
* What can emit nothing in our IL: comparing the `col` and `local` IL, the colourer removes exactly one integer tree
  temp before arm 1, t418. It is the `mov t418,[esi+14h]` that feeds the switch value t422 (`t422 = t418`): t418 is
  coalesced into t422 and never reaches RegForTemp. If it were not coalesced, it would be the extra pick before
  arm 1, since an eax -> eax copy disappears. This is the coordinator's suggestion, and it fits adv:409.
  Nothing is coalesced between arm 1 and arm 2. The second m_n08 web (#72, 0xaa/0xab) lies between them, but it
  cannot be a tree temp (cross-block limit above), so the second pick's source is not identified.
* m_n08 pair: `tree:363` (and `split:363:72` + tree) ICE. The repro `if (m_n08 == 0xa8 || m_n08 == 0xa9)`
  (build/iloracle/rep/pair.cpp, deleted) ICEs the same way. **sh3.exe's pair value cannot be a tree temp; it is a
  candidate in eax as in ours.**
* C++ tried on a copy:
  * The handler written inline (handler as a tree temp) needs 2 picks (403/408) and leaves 6 bytes (arm 1's copy
    `mov X,ecx`). That is worse than the local plus forced decisions, so the oracle does not support removing the
    local as is.
  * `int s = m_n14; switch (s)`, a volatile read and an `(unsigned)` switch: identical to base.
* Candidates to try next: spellings that keep the m_n14 load and the switch variable apart (the copy not
  coalesced), and a case-0 form where the m_pHandler load is single-use but not inside a block-scoped local.

## What an `adv:` verdict means (2026-11-15, fable2): picks in blocks that are merged afterwards

**Solved: Attack and CreateMapViews are MATCH from source** (codegen-recipes item 147). The "invisible rotation picks"
are not temps of a special kind. RegForTemp runs before c2 merges identical tails, so a statement the source has twice
is picked twice and one copy disappears afterwards:
* Attack: `Reset(); return;` at the time-out and at the end of each of the two heading arms, the two
  `ForwardMessage` calls in each arm. `adv:409` is the time-out's Reset pick, `adv:406` is arm 1's own body (three picks
  that step the cursor by 4, because a vtable load skips ecx once `this` is in it), `adv:398 col:3:edx` is the handler
  read inline. The t418 / t422 coalescing reading above is not needed.
* CreateMapViews: the `g_mapViews[i] = ..` store in each `case` (the first copy's `mov reg, [g_mapViews]` is
  `adv:214:2`), and `new CMapView*[n]` (`adv:226:2`: one lowering temp fewer).

**How to read a verdict.** Write sh3.exe's eax/ecx/edx sequence in layout order as a strict rotation; each jump is one
invisible pick or a dropped block whose picks sum to that step. Then look for code reached from two places (a `goto`,
`||` of two arms with a common body, a store after a `switch`, a shared exit call).

**Batch driver.** `ilbatch.py LIST.txt OUT.jsonl [--depth 4] [--jobs 1] [--maxcand N] [--minutes M]` runs the greedy
search (every `adv:T`, `adv:T:2`, and `col:S:REG:NTH` for each other available register) per function and appends one
JSON line: base score, the steps, the verdict MATCH / PARTIAL / NONE. Results over the tie DIFFs of game/, Menu/,
menubase/, Mission/, sh3commands/ (private run, 1 job, 15-20 min cap each):

| function | base raw | verdict |
|---|---|---|
| menumanagers UpdateMouse 0x4ca120 | 1 | NONE (33 tried): the `ja` / `jne` of the first dragging test is not a register decision |
| Sea Gauss 0x504800 | 3 | NONE (7): `pop esi` / `fxch` order (scheduler) |
| Env GetType 0x50b020 | 5 | NONE (37): scheduler |
| NavMap CreateMapViews 0x4a8e40 | 6 | MATCH `adv:226:2 adv:214:2` -> matched from source |
| WaterObject SetupShaders 0x5022c0 | 6 | MATCH `adv:549` (or `adv:549:2`): the x87-made t549 takes edx with eax free in ours |
| scene SetupSky 0x4d6dd0 | 11 | NONE (144): store order |
| scene CGameSim::Message 0x4d9eb0 | 11 | NONE (78) |
| MapTools CSubTypeList::Fill 0x4a9d50 | 12 | NONE (187) |
| CrewAI SelectAttackTarget 0x4c4490 | 14 | NONE (90): scheduler (stores sunk past two pushes) |
| MapGrid DrawSubGrid 0x49b860 | 19 | PARTIAL `col:15:ebp` -> raw 6, 108/109 instructions; no second decision helps |
| NavMap AddBitmap 0x4a5a10 | 24 | NONE (129) |
| menucontrols MenuEditBox copy ctor 0x4d5880 | 26 | MATCH `adv:131` -> matched from source (`new(__FILE__, __LINE__) char[m_maxLen + 1]`: with the size in operator new[]'s parameter the `len + 1` lea is an advancing pick) |
| CrewAI Attack 0x4c2440 | 30 | MATCH `adv:409 adv:406 adv:398 col:3:edx` -> matched from source |
| menucontrols MenuCheckBox ctor 0x4d5250 | 42 | NONE (39): store order |
| SubCmd ExecuteCmd 0x512570 | 45 | NONE (240 of the candidates, capped) |

NONE means the difference is not reachable by forcing register decisions: instruction order (scheduler), structure or
frame slots. SetupShaders: t549 (`c[12][3] = m_foam->m_14`, a float copied through an integer register) is made by
the x87 phase after colouring; sh3.exe's edx needs eax (the m_foam pointer) still busy at its pick, or one more pick
before it. Source forms measured (none matches): the store at each of the six earlier positions (pos 1 gives the right
registers, with the copy emitted before the x87 loads), a `float w` / `int w` local read at seven positions, inline
vector setters (`SetQ_(c[12], tx, tz, scroll, m_foam->m_14)`: the value goes through the x87 stack).

### A second source of invisible picks: a reload behind an ambiguous store (2026-11-15, fableB2)

SetupShaders 0x5022c0 (`adv:549`) is MATCH from source without any merged tail. The extra pick is a real temp of our own IL
once the source is right: `SetVector(c[12], tx, tz, scroll)` stores through the inline's pointer parameter, c2 treats those
stores as ambiguous, `m_foam` is read again for the next statement (`t672 <- [esi+350]`, a rotation pick, eax), and a late pass
deletes the `mov` because eax still holds `[esi+350]`. The cursor step of the deleted load is what `adv:549` forced. So read an
`adv:T` on straight-line code as "one more load of something already in a register, just before T", and look for a helper
whose pointer argument would make c2 forget that load (codegen-recipes item 154). The batch over the remaining ties of game/,
Menu/, menubase/ (11 functions, depth 4, 12 min cap; results in re/progress/diff_classes.md, fableB2 section) found no further
MATCH verdict: 6 PARTIAL (one decision each, none below raw 15), 5 NONE.

**Scoring pitfall.** `lookup()` takes the original's extent from the report's `size` field, which is the size of *our* code.
For a size-diff DIFF set `TP_SIZE=<original size>`; without it a variant that reaches the original size is compared with a
truncated original and scored as a DIFF.

### A third reading of `cur:` / `adv:`: one of OUR picks is no pick in sh3.exe (2026-11-17, fableX7)

gameinfo ResetPatrolState 0x4e10e0 (`cur:544:eax` MATCH) had no extra pick to find: the temp the force names (the zero of
the m_reported fill) is a colourer variable in sh3.exe's compile and never reaches RegForTemp, so the cursor still stands
behind the previous pick. A value is such a variable when the optimizer cannot fold it, e.g. a local cleared by `memset`
(the intrinsic is expanded behind the optimizer). So read a `cur:T:REG` verdict three ways: a pick too few in front of T
(merged tails, a deleted reload), or T itself not a rotation temp. **Probe method:** copy the function into a stand-alone
probe, run the same force on the PROBE to get its target listing, then grid spellings against that target with
`ilpatch.py SRC.cpp FUNCSUB --rft` (0.4 s each; codegen-recipes item 190). For scheduler verdicts (`sch:`) compare the IL
at `opt` with the listing first: Gauss 0x504800's node was the assignment of a call result to a local (item 190 B).

## Cost and what it is worth

* Debugged compile: Game.cpp about 0.5 s, WaterObject.cpp about 1.5 s, CrewAI.cpp about 2 s. The debugger adds
  little, since only the hooked addresses trap.
* The forced-decision search found MATCH on 2 of 3 targets within 1-4 greedy rounds (5-10 minutes in total), and on
  Activate it isolated the one byte that is not a register tie. Before this, the same functions took hours of
  source permutation each without reaching a match.
* IL edits answer a narrower question: "is this IL state reachable and what does it give?" They confirmed Activate's
  candidate mechanisms and refuted Attack's m_n08 reading. They cost about 30 minutes per new kind of edit, to find
  the invariants c2 checks (placeholder locations, block locality).
* It does **not** produce C++. It turns each DIFF into named IL facts ("t658 must not rotate", "t418 must not
  coalesce", "the jcc must not be threaded"). That narrows the source search but does not do it.
* **Next:** a batch driver over every sh3.exe DIFF whose c2trace/c2col traces show rotation or colourer differences
  (ilsearch greedy, depth <= 4, report "k decisions to MATCH" + the decision list). Group the functions by
  mechanism; then do the IL and C++ work on one representative per group. Also worth hooking: the scheduler pick
  0x107b4f08 and the frame-group sort 0x107ae0c4 as two more force kinds (same pattern as `col:`), and an
  emission-side force for the branch target (Activate).

## Stand-alone c2 (checked, not pursued)

cl /Bd shows `c1xx.dll -il <TMP>\_CL_xxxxxxxx ...` and `c2.dll -il <same> ...`. Both are DLLs that cl.exe calls
in-process through the export `InvokeCompilerPass`. A small host could call c2 on kept `_CL_*` files (cl deletes
them, so the host would also have to run c1xx or snapshot them). That would allow parallel reruns without the
debugger. But those files hold c1's trees in an undocumented binary format, and editing them is much harder than
editing c2's in-memory IL at a chosen stop. The debugged runs are already 0.5-2 s, so there is no speed reason.
