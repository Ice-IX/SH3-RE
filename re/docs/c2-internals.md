# c2.dll internals: reading the scratch-register decision directly (cl 13.10.3077)

Research prototype, 2026-11-13. Tools: `re/experiments/c2probe/`. Target: `E:\tools\vc71\bin\c2.dll` (13.10.3077,
1,867,776 bytes, sha256 bcd28f39...e81e, preferred base 0x10700000, no ASLR on the image). Every address below is in
that build. The tools only run cl.exe unmodified under a small ctypes debugger: software breakpoints in c2 plus
hardware data watchpoints. Nothing is patched.

## Summary

* **No diagnostic switch dumps IL or allocation.** c2's option table (0x108664d0, 12-byte entries {name, target, flags})
  has `-db#`, `-off#`, `-ef#`. The strings they store (0x108a9570/74/68) are never read by code, so in this retail build
  they are leftovers from debug-build switches. The other `/d2` knobs are the known inliner limits (`-inlS#`, `-inlT#`,
  ...), `-Loop#`, `-vol#`, `-stkfill#` and so on. Microsoft's public symbol server has no PDB for this build
  (c2.pdb GUID e1b1d36b-c394-45ae-b5bd-5858c23e9e21 age 2: HTTP 404). The binary is PGO-split: hot blocks in
  0x1071-0x107b, cold blocks and ICE sites in 0x107c+, with ICE asserts naming `P2\color.c`, `lower.c` and others.
* **The scratch-register (item 96) decision can be read exactly**, from a breakpoint on one function. For each
  lowering temp it gives the temp, its preference, the round-robin cursor before and after, the busy registers and the
  register taken. The per-function pass order, the IL node layout and the operand rewrite are mapped well enough to dump
  each function's lowered IL just before register rewriting (`c2il.py`).
* The global allocator (`color.c`, for IL variables) is **mapped** (section "Global colourer"): which symbols are
  candidates, the exact priority formula, the order and the register choice. Live-range
  splitting is decompiled (region pass 0x1078b2aa, data flow 0x1078b51c, rewrite 0x1078b93a; parB4). The x87 allocator and the frame packer are mapped (2026-11-14, parB3).
* **Where temps come from is mapped (2026-11-14, parC5):** value numbering 0x107637f3 makes an optimizer temp per
  value, the localize pass 0x1075fd04 turns every single-use one into a tree temp, the lowering and the switch
  lowering make the rest (section "Where temps come from"). Tool: `c2origin.py`.
* **The operand order of add/mul is mapped (2026-11-15, fable1):** a stable descending merge sort on a hash key made of
  temp numbers, run late in the global optimizer; the address-mode pass takes the first operand as base (section
  "Commutative operand sort"). Tools: `c2keys.py`, `ilpatch2.py`.
* **The instruction scheduler is mapped (2026-11-14, parB6):** a list scheduler over a DAG per scheduling region, with a
  priority of 1024 x (height + successor count), +32768 for a memory read, +2^23 for call-argument chains, a ready list
  sorted by priority with ties to the IL ordinal, and an in-order unit model (one instruction per unit per cycle, 3 per
  cycle, a per-unit backlog). Split reloads at an edge are emitted in ascending colourer-node index (sections
  "Instruction scheduler", "Split reloads at an edge"). Tool: `c2sched.py`.

## Per-function pass driver (0x107afff0..0x107b0060, esi = function object, also at [0x108a9128])

```
0x10760539, 0x1075f923 (global optimizer), 0x10770532, 0x1077c937,
0x1077c08e   global register allocation: IL variables ("vN": CSEs, user variables, this-copies) get registers;
             writes the register symbol into each operand (+0x1c) at 0x10785f15
0x10774f92   local pass: walks the blocks in layout order, per instruction 0x10775667 (free dying registers)
             + 0x107755de (rewrite operands); a lowering temp ("tN": push-argument loads, vtable loads, lea of
             a local buffer, ...) met for the first time with no register goes to RegForTemp 0x10775acc
0x10786b16, 0x1075c99b, ... (later passes; the scheduler is after the register passes: ours hoists the
             KillTimer hWnd load above `push eax` only because it got ecx)
```
Function name: `*(*[0x108a9128] + 4)` (decorated).

## Data structures

* Register symbols: static, 0x60 bytes each, at `0x108a97a4 + 0x60*n`, number at +0x1c: 1 eax, 2 ecx, 3 edx, 4 ebx,
  5 esp, 6 ebp, 7 esi, 8 edi, 17 al, ... The name table for /FA is at 0x10867e20 (pointer per number).
* Class register lists: 0x108a9738 int {1,2,3,7,8,4,6,0} = eax ecx edx esi edi ebx ebp; 0x108a9758 {58..65} and
  0x108a977c {66..73} are the other classes (the byte/word sub-registers, which have cursors of their own).
* `REGS` 0x108a74f0: dword per register number, the symbol it currently holds (0 = free). 0x108a7638: a per-register
  "dirty" flag.
* Interference 0x108a73c8[reg] -> -> sorted chunk list {base = temp# & ~31, next, 32-bit mask}: temps that may not use reg.
* IL instruction: +0 next, +4 opcode (0x001 mov, 0x012 lea, 0x00d push, 0x00e call, 0x00f jcc, 0x010 jmp/ret, 0x02f
  cmp/test, 0x2ab entry), +0x14 block number, +0x28 source operand list, +0x2c destination operand list.
* Operand: +0 next, +8 kind byte (1 symbol/register, 6 memory, 7 immediate, 4 label, 0xb/0xc call pseudo-operands),
  +0x14 flags (0x1000 = last use), +0x18 IL symbol, +0x1c location (= +0x18 until allocated, then a register symbol);
  memory: +0x30 displacement, +0x34 base operand, +0x38 index operand. Symbol: +0x1c number, +0x30 preferred register
  symbol (for temps).
* Heap: c2 allocates its arenas with malloc (IAT 0x1086607c). The block addresses change from run to run (heap
  randomisation, about 0x500000 apart), but the malloc sequence and the offsets inside each block are deterministic.
  `t3_watch.py` uses this: run 1 finds the block index and offset of a node, run 2 arms a hardware watchpoint when that
  block is returned.

## RegForTemp 0x10775acc(opnd, instr): the item-96 rule from the inside

1. **Preference first** (temp sym +0x30). It is set (a) for a `mov` family op (opcodes 1, 0x11f, 0x1de, 0x17f, 0x181,
   0x125, 0x189) whose source is a register-resident symbol (a copy: "an operation on the call result reuses it"), and
   (b) for `lea` (0x12) from memory with a base and no symbol displacement (prefer the base). If that register is
   free and does not interfere, it is taken and **the cursor does not move**.
2. **Round robin** (only when the speed flag 0x108a9208 is set, i.e. /O2): the cursor 0x108a7d0c points into the int
   list. Starting there, the loop takes the first register that is free in REGS and does not interfere; past edx (or a
   0 entry) it wraps to eax. The cursor is then set to the entry after the one taken. It is reset to the list head at
   every function start (0x10775844) and at IL opcode 0x2d3. Opcode 0x2d3 is inserted only when the `-ZI` flag
   (0x108a9138, edit-and-continue) is set, so it never occurs at /O2.
3. If no scratch register is free: the full list (esi, edi, ebx, ebp; 0x10776d36), cursor unchanged; after that a
   spill heuristic (0x10714cdc).

So item 96's "precoloured temps neither take part nor move p" means exactly this. Call results, `this` copies and test
operands are IL variables that the global allocator colours, so they never reach this function. "An operation on a
variable is a new temp" means a lowering temp without a preference. A temp whose register equals its source is either a
preference hit (no move) or a round-robin hit on the same register (move). The allocation order is block layout order at
rewrite time, then instruction order. Temp numbers do not matter: `volatile HWND m_hWnd` renumbers every temp and
changes no register.

## Global colourer 0x1077c08e (color.c): candidates, priority, order, register (mapped 2026-11-13)

Driver: 0x1077c08e -> 0x1077dfd0 (pre-pass, speed only), 0x1077c367 (build), 0x10780353 (frame-pointer
decision), 0x107821a7 (colour, then 0x10785eb0 rewrites operand +0x1c from node +0x10).

**1. Candidates (0x1077e845, called from 0x1077c367).** Walks every symbol (0x60-byte records, canonical ones:
sym+8 == sym) and gives a "global info" record (sym+0x34) to:
* kind 3 (temp) only when **sym+0x14 == 0**. Tree temps made while c2 builds IL from c1's trees (0x1075d030 /
  0x1075d749, pass 0x1075da90 under 0x1075f8f4) carry their defining instruction in +0x14 and stay with the local
  allocator (RegForTemp): push-argument loads, vtable loads, single-use loads. Temps the global optimizer makes
  (CSEs: m_sound loaded for test + call, m_66c loaded for test + push; copies; `&this->m` bases) have +0x14 == 0.
* kind 4/5 (parameters / locals) when enregisterable (flag +5 bit 2); kind 7/8 always; kind 10 (small structs)
  field-wise; everything else (address taken, aggregates) not.
* 0x1077ff3b drops a symbol whose info count (+0x14) is < 1 and makes one **node** per web (0x1077c10f, 0x48 bytes:
  +0 symbol, +4 byte 2, +0x1c node index, +0x20 available-register set, +0x28/+0x2c first/last block, +0xc
  priority, +0x10 register (symbol at 0x108a97a4 + 0x60*n once coloured), +0x14/+0x18 list links, +0x24 reference
  count, +0x38 preference list {next, register, count}, +0x40 benefit, +0x44 first-appearance ordinal).
  Measured: single-use spellings never become candidates. A local `h = m_hWnd` used once, dead stores, `h = h`,
  comma forms, inline parameters, an unused duplicate load before the use (`HWND x = m_hWnd;`, `(void)m_hWnd`,
  a dead compare, a dead `*(void**)m_sound`) are all folded before IL building and give the same tree temp. A local
  that is really used twice (`if (!h) return;`) becomes one, but that changes the code.

**2. Priority (0x10782473, per block B of the function, hook 0x107828e8).** Not PGO: W(B) = 1 << byte[B+0xa6]
(2^loop depth). R(B) = number of distinct register values referenced in B: candidate nodes referenced there plus the
other enregisterable symbols referenced (a set counted by 0x10782133). For each node live in B:
```
referenced in B:  prio += W * R * savings_B      savings = 2 per int reference at /O2 (0x1078002f / 0x107801c0;
                  benefit += W * savings_B        x87 values 1); +0x24 += 1 per reference
live, not referenced:  prio -= W * R
```
Op 0x26b references subtract 2*W from the benefit (call-site cost). Checked exactly on Activate: `this` = 4+6-2+6+12
+6+4+4 = 40 over its 8 blocks. This is item 87's model in closed form: "F * R / L" is really R times the savings
minus R for every crossed block. A reference in a dense block counts more, a crossed sparse block costs R.

**3. Order (0x10782b26 / 0x1078482f, loop 0x10782a4d).** For each register class (0x107821a7 counts down
from class 6 to class 0) the nodes form one list sorted by **priority descending, ties to the LARGER +0x44** (first
appearance: of two nodes with equal priority the one that appears later in the function pops first. Corrected
2026-11-15, fableB3 / fableB4: every equal-priority pair of the c2col traces of CTerrain::Update 0x50a9c0 and
CMineFields::AddLine 0x50c390 pops in descending `tie` order, e.g. prio 130 tie 89 before tie 75, prio 120 tie 306, 300,
262, prio 300 tie 206 before 190; the earlier text said "smaller"). The loop pops the head:
* benefit <= 0: not coloured (0x107896c5: memory, or put back after a split);
* flag 4 clear: 0x1073fea0 first (a coalescing attempt, not mapped);
* no register available (*(node+0x20) == 0): 0x10722cbb, memory;
* else 0x1078368e (prepares the colour, can split the live range: NEW nodes appear in the trace), **0x107833f2
  (pick)**, 0x107831f7 (update the neighbours' available sets).

**4. Register choice (0x107833f2, hooks 0x10783432 / 0x107834a4).** cost[r] = 0. For every uncoloured interfering
node N with benefit > 0, add N's preference counts for registers N can still take, and add 100 x N.benefit to the
single register of an N that has only one left. Subtract the node's own preference counts (+0x38: one per copy
from or to a register, e.g. `this` arriving in ecx (x1), a value passed as a thiscall `this` (ecx x1), a call
result (eax x1)). Then take **the first register of the class list eax, ecx, edx, esi, edi, ebx, ebp
(0x1086917c[class]) that is available and has the lowest cost** (strict <, so ties go to the earlier one). A value
live across a call has no eax/ecx/edx available, so it takes esi, edi, ebx, ebp in that order (item 87's first fit).
After the pick, every copy-related uncoloured node gets a +1 preference for the register (the +0x38 list).

So which callee-saved register a value gets is set by (a) priority order (2.), (b) which interfering values were
coloured before it, (c) preferences and the 100 x benefit term only between registers that are otherwise tied.

### CGame::Activate in colourer terms

Candidates in the repro and in the real TU: `this` (prio 40, esi), m_sound (#163, prio 20, ecx by its thiscall
preference), m_66c (#172, two webs, 18 and 16, eax), the condition byte (benefit 0, skipped). The vtable load (t184)
and the three hWnd loads (t183/t182/t180) are tree temps (+0x14 = the defining `mov`), so they never reach the
colourer. Mechanisms 1 and 2 would both give sh3.exe's registers: the colourer gives eax to either value (eax is
free there and costs 0) and RegForTemp's cursor then stands one step back for the later loads. Both need the load
to be an optimizer temp, and c2 makes those only for an expression that is computed twice, copied or
multiply defined. Every single-use spelling tried (above, plus `if (T* s = m_sound)`, `ISnd& s`,
`if (UINT_PTR id = m_66c)`, a function-pointer KillTimer, an `HWND h` before the test (c2 sinks it back into the
branch)) leaves the IL unchanged. `HWND h = m_hWnd` at the top of the function or used twice does make h a
candidate, but it changes the code. **No natural source form; the original's IL had either a second use
of the vtable/hWnd value that later passes removed, or a construct not reproduced.**

### Other register-tie DIFFs read with the colourer (c2col.py / c2colvar.py)

* **PageGame DrawPlayerName 0x44c860 (CSR, esi/edi):** a priority order. names (#8, ternary result) prio 25 ->
  esi, cam (#5, parameter) prio 21 -> edi (cam's available set has lost esi to names). sh3.exe needs cam >= 25 (a tie
  goes to cam, the larger ordinal 77; corrected 2026-11-15, fableX2: `pri:5:4` is MATCH), i.e. +4 for cam or -4 for names. Per block, cam gets +12 / -4 / -2 / -3 / +12 /
  +6 and names gets +4 / +6 / -2 / +4 / -3 / +16. Writing the GetPlayerSlot call inside the GetPlayer argument
  (`names->GetPlayer(...GetPlayerSlot(..))`) flips the order (cam 22 esi, names 21 edi), but it adds an ebx save
  (+2 bytes): not neutral. `names && geom` raises names (27). Early returns, the else form and `if`-built names do
  nothing (s_dpn*.py).
* **WaterObject SetupShaders 0x5022c0 (SCR, 6 bytes):** not a phase. Every earlier rotation decision agrees. At
  `c[12][3] = m_foam->m_14` our tree temp t549 takes eax (cursor eax; m_foam, coloured eax, dies at that load),
  and sh3.exe has edx there, then eax and ecx for the next two temps. That is exactly what you get when the m_14
  load is a coloured candidate: eax holds m_foam, ecx is busy (v419), so the pick is edx, and the cursor does not
  move. Same need as Activate, an optimizer temp for a single-use load. A float local (early or mid), a CSeaFoam*
  local and the store moved first: none (one changes the code).
* **CrewAI CAttackTask::Attack 0x4c2440 (SCR + a moved block):** a phase. sh3.exe's first push-argument load
  (`[esi+0x10]`) starts at ecx where ours starts at eax, so the original has one rotation temp more before it. In
  ours the values before it are both colourer candidates and leave the cursor at eax: the m_n14 switch value
  (#416, eax) and the m_n08 value compared with 0xa8 and 0xa9 (#363, a CSE, eax). One of them was a tree temp in
  the original. The block-order hunk at 69 comes on top.
* **MapTools CSubTypeList::Fill 0x4a9d50 (SRC):** the reload order of three split values at a loop entry (edi,
  ebp, ebx against sh3.exe's ebp, ebx, edi) plus a store order that follows a scratch-register swap. These are
  live-range-split reloads (0x1078368e / 0x107831f7, not mapped). The trace shows the 100 x benefit term at work
  (cost ebx:800 for a neighbour left with only ebx).

**Candidate source fixes:** none code-neutral was found. The colourer view turns each case into a number, so the
next probes can be targeted: DrawPlayerName needs +5 on cam (a dense-block cam reference, R x 2 per reference),
and Attack needs m_n14 or m_n08 as a tree temp.

## x87 allocator 0x1071133c: which float values live on the x87 stack (mapped 2026-11-14, parB3)

Called from the colour driver 0x107821a7 (`test byte [func+0x8c],0x10` -> 0x10710858 -> `call 0x1071133c`) before the
integer classes, for functions with float code. Its nodes are made by the same 0x1077c10f as the integer ones (the
`kind 13` NEW lines of c2col.py are its pseudo nodes); a variable it accepts gets node +0x10 = 0x108aa344 (the
x87 "ST" symbol #31) and every operand later reads `vN=t31..t3x` in c2il.py.
* **Candidates:** enregisterable float/double locals and parameters and optimizer temps (CSEs). A local that is
  assigned once and read once is forward-substituted before IL building and never becomes one (`u3 = u2 * u` used
  once is the tree `u2 * u` at its use). **Array elements are candidates of their own** (each element of a
  `float t[3]` is a field symbol), and they are not forward-substituted.
* **Priority (0x1071128c, per block, W = 1 << loop depth):** a definition adds 2*W for a 4-byte value and 4*W
  for a double (op 0x26a spill points subtract 1/2); a plain use adds 0 for a 4-byte value at /O2 (0x10711268
  returns 0 when size == 4), so float priorities count definitions; every block boundary the value is live
  across costs W; call sites (op 0x26b) cost 2 or 4. Benefit (+0x40) follows the same sums.
* **Order (0x107118e8):** priority descending, ties to the larger +0x44 = the IL ordinal of the value's last
  reference (0x1077fae3 rewrites it at every reference). 0x10710b32 drops nodes with benefit <= 0 (memory).
* **Test (0x10712541):** for each already accepted node N and each instruction of N's kill list (+0x3c, the last
  uses found by 0x1071128c), 0x10711cce checks whether the candidate X is live there. If it is, it tries to move
  N's pop below X's range (N then stays on the stack past its last use and is popped later with
  `fstp st(i)` / `fxch; fstp st(0)`, raising every instruction's depth byte +0x16 by one; refused at depth >= 7 or
  across a store to another stack variable); if the move is impossible X is rejected and stays in memory
  (`fst [home]` at its definition, `fmul [home]` at its uses). A rejected node can come back split with a lower
  priority (c2col.py --x87 shows a second `X87 test` for the same symbol).
* **Consequences for source forms:** which named floats are stack variables and which ones are spilled is decided by
  the candidate set, so the lever is what becomes a variable: a cubic's powers written as an array
  (`float t[3]; t[0] = ..; t[1] = t[0] * t[0]; t[2] = ..`) are three candidates that are never substituted, the
  order (definitions, then last use) rejects t[1], and t[1] is stored into the array's frame object. This is the
  shape of sh3.exe's Ease 0x4cc270, LoadPath 0x493a10 and BezierPatch 0x5070f0 (all MATCH with it, parB3).
  The kill-point moves (values kept past their last use) are a by-product of the test; GetHeight 0x507f70's h2/h3
  (sh3.exe keeps them, ours fxch-consumes them) did not move with any variable/array grouping tried.

## Frame slots: home records, the packing list and the packer (mapped 2026-11-14, parB3)

* **Homes:** while c2 reads a function's IL (0x10770e16 -> 0x1076ed94) every local gets a provisional offset from
  the bump allocator 0x1077479d (cursor 0x108a9218, aligned, growing downwards), stored in the home record
  (sym+0 -> +0x18; flag 0x800 at +0x20). These are not the final offsets.
* **Packing list (0x10788642, called from the local rewrite pass 0x10774f92 via 0x107855c1):** the symbols that
  still have memory references after both register allocators, kept sorted by **size (+0x20) ascending, then
  weight (+0x38, the summed W of the memory references) descending**; a symbol met for the first time goes behind
  the others of its size and moves forward while its weight exceeds its predecessor's, so equal weights keep the
  order of the first memory reference. Enregistered values that lost every memory reference are not in it.
* **Packer (0x10790ad6, called at 0x1079009a):** parameters (kind 5) are groups first; every other symbol joins the
  first group whose size is >= its own and whose members do not interfere with it (live-range bit sets,
  0x1077b3c9) and otherwise opens a group (0x10791426). Offsets are then allocated with 0x1077479d from the last
  group to the first: the first groups (small, heavily used) sit at esp+0, the last (large, rarely used) at the
  frame top. A member gets its group's base offset. If joins happened and the total exceeds 0x6f bytes the
  packing is redone without joins; above 0x80 the groups are sorted (0x107ae0c4, next section); with an ebp
  frame (uVar4) the order is reversed. Then 0x107b2b08 adds the frame base (function +0x44/+0x45) to every home.
* **Unreferenced slots:** an aggregate is one packing symbol of its full size, so an array whose elements were
  enregistered except one keeps its whole size and the enregistered elements leave unreferenced bytes. LoadPath's
  "two unreferenced 4-byte slots on both sides of t2" (sh3.exe 0x38/0x40, t2 at 0x3c) is exactly a `float t[3]`
  sorted between the 8-byte prev/cur and the 32-byte q, with t[0] and t[2] on the x87 stack; Ease's u2 at tan+8
  is `float u[3]` packed into the dead group of a 4-byte `tan` (scalar, `&tan` to GetDefBezierTangents).
* **Reading a frame:** the slot order bottom-up is the list order, so a difference in the order of two objects of
  one size is a weight difference (number of memory references x W) or a first-reference order; an object of
  another size between two of the same size is an aggregate (array/struct), not a scalar. Tool: c2frame.py.

### The group sort above 0x80 bytes: 0x107ae0c4 (mapped 2026-11-14, parA5; disassembly of a copy of c2.dll)

* **When:** after packing (0x10790da4): if the frame total (`[esp+0x1c]`) is > 0x80, or option byte
  `[[0x10883370]+0x1ea]` bit 0 is set and the function's `+0x50` is non-zero, the packer calls
  `0x107ae0c4(ecx = [0x108a789c] = first non-parameter group, edx = [0x108a788c] - 1 = last group, push ebp-frame flag)`.
  The parameter groups below `first` are not moved. Offsets are handed out afterwards as before (last group at the
  frame top, cursor -= size, aligned down by the group's alignment `+0x14`), so the sorted index order is the
  bottom-up frame order.
* **Group record** (array `[0x108a7890]`, 0x1c bytes): +8 size, +0xc weight (summed W of the members' memory
  references), +0x10 offset (parameters), +0x14 alignment, +0x18 bit 0 a flag (0 in every SH3 frame traced).
* **The sort is K&R's quicksort** (The C Programming Language 4.10, swapping 7-dword records with `rep movsd`):
  `if (lo >= hi) return; swap(lo, (lo+hi)/2); last = lo; for (i = lo+1; i <= hi; i++) if (cmp(lo, i) < 0)
  swap(++last, i); swap(lo, last); sort(lo, last-1); sort(last+1, hi)` (the second call is a tail loop).
* **Comparator 0x107ae9c2(pivot, i):** a flag difference first (flagged groups go last in an esp frame, first in an
  ebp frame); then `key = weight * 1000 / size` with C integer division (`imul 0x3e8 / cdq / idiv`) for both:
  -1 when the pivot's key is smaller (the element moves left of the pivot), +1 when larger, **0 when equal (stays
  right)**. So groups are ordered by descending integer density, and **equal keys are not ordered stably:** the
  partition steps (middle pivot, swaps with `++last`) decide them, which depends on every group in the range.
* **Consequences:** "near ties" are exact ties of the truncated key (PageLoadCareer Message: date 4/256 and dirA 4/260
  both key 15, dirB 2/260 and sav 8/1024 both 7; BuildCrewPage's key 37/10 = 3700 vs k 14/4 = 3500). Two
  equal-key groups can be swapped by a change anywhere in the list: one weight unit on an unrelated 4-byte group,
  one group more or less, or the pre-sort order (size ascending, then weight). A density change that leaves the key
  equal does nothing by itself.
* **Tool:** c2frame.py prints the list before (`pre`) and after (`post`) the sort with each group's key, replays the
  sort (`kr_sort`, checked: `sort simulation agrees` on all 44 sorted frames of PageLoadCareer, PageBarracks,
  CareerUtils and PageUboat) and lists the members of each sorted group with its final offset (`GROUP` lines).
  `kr_sort(recs, lo, hi, ebp)` and `sortkey(weight, size)` can be imported to replay "what if" edits of the list.

## Live-range splitting of uncoloured webs (located 2026-11-14, parB3)

The second round of NEW nodes in c2col.py output (the same symbols again, after the first colour loop) is not made
inside the pop loop's prepare step (0x1078368e: no node is created there in LoadCursors) but by the region pass
0x1078b2aa, called after the class loop (and from the x87 allocator for rejected x87 nodes): for the set of
uncoloured symbols it marks the blocks where they are live (block +0x50 sets, flag bit 0 of +0x18), gives each
symbol a bit (up to 32 per round), builds region-local webs (0x1078b346 / 0x1078b51c / 0x1078b372 / 0x1078b79c,
these are the new nodes) and colours them, then 0x1078b93a inserts the loads and stores at the region boundaries.
So "where a split reload goes" is a region boundary of 0x1078b93a: LoadCursors' `c` is reloaded at the loop top in
ours (region = header + body head) and at the latch compare in sh3.exe. The region construction is not decompiled
further. c2col.py --splits tags nodes created during 0x1078368e / 0x107831f7 (none so far; the region pass's nodes
appear untagged after the first loop).

### Region pass decompiled (2026-11-14, parB4; REA on a copy of c2.dll)

* **0x1078b2aa(func, set)**: the region is the list of blocks (func+8 list) whose live set (+0x50) meets the set of
  uncoloured symbols (0x1077b3c9); each region block gets a record {next, prev, block, saved +0x40, saved +0x44} and
  flag bit 0 of +0x18. The symbols are taken 32 at a time (bit in sym+0x10, flag 2 of sym+5); per round 0x1078b346
  computes the local gen/kill sets, 0x1078b51c solves the data flow, 0x1078b372 / 0x1078b79c build and colour the
  region webs. After the rounds 0x1078b93a rewrites the operands, then the nodes are freed (0x10784d3b).
* **0x1078b51c (data flow, bit vectors over the region blocks):** forward to a fixed point, in = OR of the
  predecessors' out (+0xc list), out = in & ~kill(+0x34) | gen(+0x30); then backward over the successors (+8 list)
  ANDed with the forward result (+0x24): a symbol's region web exists in a block only where it is both available
  from a definition or use in a register and still wanted later; the result for the rewrite is kept in +0x58.
* **0x1078b93a (rewrite):** walks every region block from its kept entry set (0x1077c1df / 0x107afb21 / 0x1075a3d2),
  instruction by instruction: a source operand of a split symbol with a live web in the working set takes that web;
  with none, a last use (operand flag 0x1000) is rewritten to read the home slot (0x10780cdf for x87, 0x107ad5f9),
  any other use opens a new web at that instruction (0x107a9b5b -> 0x1077c10f: the reload point); a destination
  opens a new web (0x1078bf46). Op 0x1c pseudo instructions (the old region markers) are unlinked.
* **So a split reload sits at the first use after a block whose kill set contains the symbol** (the blocks with
  calls / no free register have kill = every bit of the round): which block holds the use decides it, not the
  register. c2col.py --splits now prints `RGN flow round` (bit -> symbol, then per region block gen/kill/forward/
  in/out/kept) and `RGN use/def` lines for every new web and every direct memory read of the rewrite.
* **LoadCursors 0x4caa00 (MATCH, parB4):** in `for (int c = 0; c < count;) { c++; sprintf(.., c); ..}` the
  increment is c's definition at the loop top (B14 gen), the body blocks kill it, so c's web is reloaded at the top
  (ours: `jmp` into the loop past `mov ecx,[c]`). Written `for (int c = 0; c < count; c++) { sprintf(.., c + 1);`
  the definition is in the latch, c's web reaches the latch compare only, and c2 reloads it there with `inc eax /
  push eax / mov [c],eax` at the top: sh3.exe's code (556 bytes, the count/c register pair follows).
* **MapTools CSubTypeList::Fill 0x4a9d50 (DIFF, 12 bytes):** the reload order of three split webs after the `new`
  block (ours edi, ebp, ebx; sh3.exe ebp, ebx, edi) is not set by the rewrite (no reload is opened there: the
  values come in on region webs), so it is the later spill/reload insertion that orders them; not mapped.

### Markers: where the region pass may not carry a value (mapped 2026-11-15, fableA10; REA on a copy of c2.dll, `c2mark.py`)

The `kill` sets of the region data flow are not "blocks with calls". 0x1078b346 walks each region block's tuples: a tuple
with kind byte +8 == 0x1c (opcode +4 = 0x2c7) is a **marker** with a bit set of nodes at +0x18; the block's kill (+0x34) is
the union of its markers' sets (plus definitions), gen (+0x30) the uses behind the last marker. Markers are made by
0x107967b2 (eax = set, ecx = instruction to insert behind; the instruction's own operands are taken out of the set; an
empty set makes no marker). Two producers, both measured with `c2mark.py` on LoadMenus:

* **Saturated instruction** (call at 0x10796891, inside the colourer's instruction walk 0x10782b5e.., run for the node being
  coloured): when `coloured global nodes live at the instruction + registers its tree temps need >= 7` (the int class;
  a call needs 3 temps, so a call with all four callee-saved registers held by coloured nodes is saturated) a marker with
  every node that has no register yet goes behind that instruction, and the block gets flag 0x40000 (+0x18). `SAT` lines.
  Above the limit the same walk calls 0x1080035e per excess register (not read).
* **Fences** (five call sites 0x107409b7 .. 0x10741286 of one pass, run after the colour loop of a round): a marker with
  the same set at the start of a block (behind its label, op 2c4) and behind the last instruction of each predecessor whose
  +0x38 field is set (jcc 00f / jmp 010 / table jump 29b). In LoadMenus one saturated run (six calls of the materials
  block, saturated when the last first-round node takes ebx) is followed by markers that read as fences of the do-latch
  block and the group-latch block (inferred from the order of the MARK lines, not from the code): markers
  behind every jump to them (the two type range tests, the switch, each `new` null test) and at the group-loop head's
  end. Which blocks are fenced (the role of +0x38) is not decompiled.

Consequences: (1) an uncoloured value (`this` at -1389 in LoadMenus) lives in a register only between markers; a "reload at
the use" and a "last use read from the home slot" are what is left when every edge around the use is fenced. (2) A value
that sh3.exe carries through blocks ours fences is either a first-round node (a short web with a positive priority: in
LoadMenus the menu ini pointer assigned again at the group latch, fableA9's probe: first round, edi) or sh3.exe's fences
differ there; for `this` in ebx from the entry to the first FindByID neither has been shown. (3) A
copy `T *self = this` assigned twice is folded back to `this` (identical object code); `p = &member` assigned twice is
not folded. (4) Removing saturated calls in a scratch twin moves the fences, not the web: other saturations appear in the
region rounds (twins tw1 / tw2 in the fableA10 record).

### The marker producers and the region webs, exact (2026-11-15, fableX1; static reading of a copy of c2.dll, `c2mark.py` / `c2fuse.py`)

This replaces the inferred parts of the subsection above ("which blocks are fenced is not decompiled", "a pass run after the
colour loop of a round"). Corrections first: `0x1075a28a(ecx = dst, eax = src)` is `dst &= ~src` (the intersection is
`0x1075a3d2`); the region pass works on colourer NODES (bit `node+0x10`, flag 2 of `node+5`), not symbols; the block sets are
`+0x40` / `+0x44` registers occupied at entry / exit, `+0x48` / `+0x4c` nodes live in / out, `+0x50` nodes live anywhere in the
block, **`+0x54` REGISTERS used anywhere in the block** (physical registers referenced, call kill sets, and the register of every
node coloured so far that is live there: 0x107833f2 adds it at each pick). `DAT_108817b8` is the function's block count.

**Driver (0x107821a7), per class.** `R = 0x107844a4(func, class, cand, limit)` is the build scan (fills `+0x50` / `+0x54`, last
uses, and already runs the saturation test below); 0x10782473 priorities; `0x1078482f` builds the list and adds to R every node
whose available set is empty from the start (each walked by 0x107a9634). Then the loop: with a pending set, unlink its nodes
(flag 2), run the region pass 0x1078b2aa on it, recompute the priorities of the NEW nodes only, drop or fold the short ones
(0x10782978: fewer than 2 references = rewritten to memory unless benefit > 0 and its definition is a reload 0x26a; exactly 2
= `x = mem; one use` is folded into the use by 0x107820b7 when the definition is opcode 1 with a memory source) and merge the
rest into the list by priority (0x1078ba60: ascending node index, each inserted in front of equal keys, so of two new webs of
one symbol with equal priority the HIGHER index pops first; new webs copy the parent's `+0x44`). Otherwise pop the head:
* benefit > 0, or (benefit == 0 and first block == last block and not class 0xd and references >= 3 at /O2): colour path;
* else 0x107896c5: (1) once, if `benefit + cost(sym) > 0` and a preferred register is still available, the node is retried
  with that single register and benefit 1; (2) once, it is deferred (flag 0x40, re-inserted further down by 0x1078a35c);
  (3) a single-block node or one whose byte `+0x34` is 0 is really left in memory (0x107891f3); (4) otherwise it gets **a
  one-node marker behind the label of every block where it is live-in** (0x107278c6, block flag 0x40000; for a node with bit 0
  of `+6`, 0x1078bee9 instead: at the live-in successors of its 0x26a definition) and becomes the pending set together with
  every other deferred node of benefit <= 0 further down the list (same marker treatment). So a value that reaches the region
  pass this way has block-local webs only: `mov r, [v]; inc r; mov [v], r` inside one block is this shape.
* colour path with an empty available set: 0x10722cbb, the node alone is walked by 0x107a9634 and is the pending set;
* colour path: 0x1078368e (prepare; the saturation test), 0x107833f2 (pick), 0x107831f7 (update): every neighbour that
  loses its last register goes into a set Sg (byte-register nodes into Sf); the fence pass 0x107a8f54 is called on Sf and on
  Sg (the two call sites 0x10740262 / 0x107a8fd8), and the pending set is the saturation-marker nodes plus Sg.
`0x1073fea0` (the "coalescing attempt" for nodes without flag 4) is expression folding: it tries to substitute the node's
defining expression into its uses (always for a region web, flag 0x20; for a first-round node only when an input is still
uncoloured, and then the node is re-queued one below its inputs); flag 4 = "tried, structurally impossible".

**Saturated instruction (in 0x1078368e for the node being coloured, and in the build scan 0x107844a4).** Blocks first..last of
the node, tuples backward. `n = nReg + nTemp + max(cD, cS)`: nReg = class registers occupied (block `+0x44` at the exit, updated
backwards; the node itself counts), nTemp = tree temps live across the tuple, cD / cS = temps defined / dying at it (uncoloured
source nodes count in cS). `limit = DAT_108b0058[class]` (7 for the int class in every SH3 trace). `n > limit`: the excess is
spilled around the tuple (0x1080035e per register). `n >= limit`: a marker behind the tuple with the set
**(candidates live across the tuple - the tuple's own operands - the nodes already popped for colouring)**,
block flag 0x40000; the union of these sets is the pending set. So the same saturated call leaves NO marker once every
candidate that crosses it has been popped or has already gone through a region pass: which loop of two twin loops gets the
markers is decided by which loop's saturating node pops first (equal priorities: the larger first-appearance ordinal, i.e. the
LATER loop).

**Single node walk 0x107a9634(node, regs)** (nodes without a register from the start, the no-register path, and the fence
pass when the set has fewer than 3 nodes or the function fewer than 100 blocks). From each block where the node is live it
follows the successors where it is live-in, carrying `W` = the registers of `regs` that stayed free and untouched since the
node's last reference (`regs - occupied`, minus every register written; a call leaves only what survives it): a one-node marker
goes in front of a use that no register reached, and at a block end when W runs empty or the walk meets a block another walk
already owns.

**Fence pass 0x107a8f54(func, S = nodes, R = class registers)**, grouping path (>= 3 nodes and >= 100 blocks). Blocks in layout
order with `+0x50` meeting S: `free(B) = R - B.+0x54`.
* free(B) empty: group 0; each node of S is walked inside the block (0x10740ebc: a one-node marker in front of a use reached
  by no free register) and later the block gets markers at both ends.
* else B joins the group of the first predecessor (edge-list order), then the first successor, that already has a group g
  with `free(B) - used(g)` not empty, and `used(g) |= B.+0x54`; with none, B opens a group with `used = B.+0x54`. A group is
  therefore a connected run of blocks through which one register stays free; groups are never merged, so a block whose
  neighbours all lie later in the layout opens a group of its own even when it is connected to an existing one.
* Then, last block first, a marker with set S (merged into a marker that is already there) on every edge that leaves the
  group: at B's start when no predecessor is in B's group, otherwise behind the last instruction of each predecessor outside
  it; at B's end when no successor is in the group, otherwise at the start of each successor outside it.
`c2mark.py` replays this from the block records at the pass entry (`predict()`): 159 of 159 grouping passes of PageBarracks,
MisFight, Game and menucontrols come out marker for marker (`observed new markers: identical`).

**Region pass 0x1078b2aa(func, pending, class).** Region = blocks whose `+0x50` meets the pending set (other blocks lose their
markers). Nodes in ascending index, 32 per round. Per round:
* local sets (0x1078b346, tuples backward): a use sets U (upward exposed) and, when nothing below it defined or killed the
  node, A (reaches the exit in a register); a definition sets A the same way, clears U; a marker's nodes are killed (U
  cleared; "home needed" M set); a last use sets D.
* data flow (0x1078b51c): liveness `in = (out & ~kill) | U`; then forward MAY availability `regIn = (OR pred.regOut) & liveIn`,
  `regOut = ((regIn & ~kill) | A) & liveOut`; then backward "home slot read later".
* webs (0x1078b372): union-find over the block-entry / block-exit points where the node is in a register, joined across
  edges, and through a block only when it has in, out and no kill; one new node per component (`+0x44` copied from the old
  node).
* flags (0x1078b79c, backward, L = regOut): a use is a LAST use (0x1000) unless the register is still wanted below it in
  the block or at the exit; a definition whose register nobody wants goes straight to the home slot; a wanted one gets a
  store 0x26b behind it when the home is read later.
After the rounds one rewrite (0x1078b93a): a use joins the web that is current; else, flagged "exit web", it reloads in
front of the tuple and joins that; else, **not a last use: it opens a local web with a reload 0x26a** (0x107a9b5b); else (a
lone last use) it reads the home slot. Markers end every web of their nodes. Edges only get reloads (0x1077c1df, for a block
with two or more predecessors: what is in a register at the block's entry and not at the predecessor's exit; the edge is
split when the predecessor has other successors).

**Reading a DIFF with it.**
* "ours `inc [v]` / sh3.exe `mov r,[v]; inc r; mov [v],r`" (or the reverse) inside one loop of two: the block has a
  saturation marker in one compile and not in the other (above). SM_Mission FindContactInSector 0x4c9c60: our loop 2 gets
  the markers `{found, #8, x87 nodes}` behind its three calls when its `#15` web (priority -18, ordinal 96) takes ebx; loop
  1's web (ordinal 46) is coloured afterwards and saturates the same calls with nothing left to mark. sh3.exe has the
  register form in both loops: no saturation marker carried `found` in either. `found` itself (one web through both loops,
  first-round priority about -72) cannot pop before the -18 webs.
* A callee-saved register "carried from the entry" (LoadMenus' `this` in ebx): the entry region web of `this` pops at
  priority 66 with esi, edi, ebx, ebp all available and takes esi (class order); sh3.exe's ebx needs two interfering webs
  coloured before it (esi and edi gone), i.e. the entry web lower than 44 (our `#1256` / `#1254` webs) or those above 66.
  The fences are not the difference: sh3.exe reloads `this` in the do-latch as well, which is the same group boundary
  (the latch blocks join the later group because the first grouped neighbour in their edge lists lies there).

## Load-op splitting, load forwarding and re-fusion at /G6 (mapped 2026-11-15, fableX1; static reading, `c2fuse.py`)

Why the same `cmp reg, [mem]` is `mov r2, [mem]; cmp reg, r2` in one place and fused in another. Three passes, all only at
/O2 with the P6 tuning (`DAT_108a91ec`, `DAT_108a91e0`):
* **Split (0x1078511f, from the local register pass 0x10774f92 behind the allocator).** Per block, tuples backward, with
  the set of busy registers: every tuple whose opcode has bit 0x400 in the table 0x10870dc0 (0x09, push 0x0d, 0x1e,
  0x21..0x34 = the arithmetic group with cmp 0x2f and test 0x33, 0x248; not mov) gets a register from the chooser
  0x10785179, and its memory operand (one per operand list; not a float-class one) becomes `mov temp, mem` in front of it
  (and `mov mem, temp` behind it for a destination). Both tuples get **bit 4 of byte +9**. The chooser is a round robin over
  eax, ecx, edx, esi, edi, ebx, ebp that restarts at each block's end and steps on EVERY such tuple, with or without a memory
  operand: first among the registers the function already uses (flags 0x108a7638), then any free one; with none free
  the tuple stays unsplit.
* **Load forwarding (0x107b5aa6, just before the scheduler).** It tracks "register == memory operand" pairs made by loads
  (reset only at a kind-0x1b tuple, not at a jcc; dropped when the register is written or a store may alias). A later
  tuple that reads the same memory takes the register instead, and 0x107428af clears bit 4 on that reader AND on the
  original load: **a split load whose memory is read again before its register is overwritten stays split for good.**
* **Fuse (0x107b7d09, from 0x107b5d82 right after the scheduler).** Backward over the function: a tuple with bit 4 is fused
  with the tuple immediately in front of it (pseudo tuples are not skipped) when that is the flagged load of a register the
  tuple reads once; a load / op / store triple becomes `op mem, ..`; `test t, t` becomes `cmp mem, 0`. Nothing else is
  looked at (no liveness, no register class). When a fused temp was ebx / esi / edi / ebp the saves of registers no longer
  referenced are deleted afterwards.
So a pair stays split when (a) the scheduler moved the load away from its user (the usual case: a load issued early among
stores), (b) the memory was read twice (forwarding), or (c) the load is not a splitter product at all (a colourer web or a
tree temp: no bit 4). `c2fuse.py REAL.cpp FUNCSUB` prints the FORWARD events and, for every flagged tuple the fuser visits,
the tuple in front of it and `fused` / `left split`.

* **PageCareerMenu Action 0x451a00 (624 / 626):** the one differing instruction (`mov edx, [g_startMonth]; cmp ecx, edx`
  in sh3.exe, `cmp ecx, [g_startMonth]` in ours) is this mechanism, not a coloured region web: in ours the pair
  `mov edx <- g_startMonth` / `cmp ecx, edx` exists at scheduling time with sh3.exe's register and order and the fuser
  joins it (`FUSE B20 .. => fused`); the day's pair stays split in both compiles only because its load is scheduled early.
  sh3.exe's pair therefore lost bit 4 or never had it: g_startMonth read once more behind that compare while edx still held
  it (forwarding; our next read is in the second `if`, behind `mov edx, [m_year]`), or the load was a real IL load (a local
  web opened by a use that was not a last use: one more use of g_startMonth in that block). Operand order, `!( == && == )`,
  and a local copy of the global in one or both statements leave the IL unchanged or move the whole function.

## Benefit bookkeeping, the short-web filter and what was checked on 30 functions (2026-11-15, fableX2; debugger, `c2short.py`, ilpatch forces)

Checked with the debugger on the 30 functions of the fableX2 list (`c2mark.py --sets` and `c2fuse.py` on each, 394 SAT lines,
about 1,150 pops), plus a decompile of 0x10782473 and a disassembly of 0x10782978. What stands, what is corrected, what is new:

* **Saturation (stands).** All 394 SAT lines have `globals + max(temps) == limit` exactly at the marker call; 314 make a marker,
  80 make none (every candidate crossing the tuple was already popped: the "later twin gets the markers" rule). The limit is 7
  for the int class and **6 when ebp is the frame pointer** (GetUnitTexture 0x4b9260: `limit 6 globals 3 temps max(3,1)`).
* **Equal priorities (stands, refined).** 290 of 290 first pops with equal priority come out in DESCENDING first-appearance
  ordinal. The 28 ascending pairs in the traces are all re-pops: a node skipped with benefit <= 0 is re-queued and then prints the
  priority of the list tail (e.g. five nodes at -445), and the re-queued nodes pop in ASCENDING ordinal. So "larger +0x44 first"
  holds for the first round only.
* **Corrections.** (1) Section "Other register-tie DIFFs", DrawPlayerName: a tie does NOT go to names. cam (ordinal 77) pops before
  names (34) at equal priority, so cam needs +4, not +5 (`pri:5:4` = MATCH, `pri:8:-4` = MATCH). (2) c2col.py's "kind 13 = the x87
  class" is too narrow: the `#0 k13` nodes are also the cached integer constants (the zero of CMenu::Init is `n3(#0 k13)`, savings
  1 per reference, `xor ebx, ebx` when coloured); an IAT pointer cached in a register is a kind-10 node (`#96 k10` = sprintf).
  (3) Marker producers seen besides 0x10796896 (saturated tuple) and the fence pass 0x107409b7..0x1074128b: 0x1071090e,
  0x107ebacc / 0x107ebbe4 / 0x107ebc02 and 0x107ecc88 (x87 allocator paths: Gauss, UpdateNormals 52, SeaFFT 20 each), 0x107308d7
  (ShowPoolRange). Not decompiled; they are one-node markers behind x87 tuples.
* **Benefit and reference count, exact (0x10782473, per operand of every tuple of a block, W = block weight).**
  * source operand, tuple op 0x26b (the store pseudo instruction): `benefit -= 2 * W` at /O2 (or, with the symbol's +0x34 list
    set, only the node's byte `+0x34` is counted up); not a reference;
  * any other source operand: `s = 2` for an int symbol, `1` for kind 13 (0x1078002f; 0x107801c0 for flagged operands gives the
    same 2 for ints): `benefit += s * W`, `savings(+0x18) += s`, `refs(+0x24) += 1`;
  * destination operand, tuple op 0x26a (the reload pseudo instruction): `benefit -= s * W`, not a reference;
  * any other destination: as a use (`+s * W`, one reference).
  So a region web that starts with a reload has `benefit = 2 * W * uses - 2 * W`, and one that starts with a real definition
  `x = ..` has `2 * W * (uses + 1)`.
* **Short-web filter 0x10782978 (hook 0x10782b10, eax = node; it runs over the first-round nodes and over every web a region
  pass made).** `refs < 2`: kept only when `benefit > 0` and the web's definition (`+0x3c`) is absent or a reload 0x26a, else
  rewritten to memory (0x107891f3); `refs == 2`: 0x107820b7, which folds `x = mem; one use` only when the definition is opcode 1
  (PageCareerMenu.cpp: 15 of 15 such webs come back unfolded); `refs > 2`: kept. Measured on PageCareerMenu.cpp (135 nodes): every
  one-use reload web of an int has benefit 0 and goes to memory.
* **Consequence (the load-op DIFF class).** A block-local reload web with ONE use is dissolved, the use becomes a memory
  operand, and the /G6 splitter + fuser give `cmp reg, [mem]`. With TWO uses in the block the web is kept: `mov r, [mem];
  cmp x, r`. The second use need not survive: two compares of the same operands are merged late (the second `cmp` is deleted
  when the flags are still valid), and a pair `jl L; jne L` (or `jg L; jne L`) to one target becomes `jne L`. sh3.exe's
  `mov edx, [g_startMonth]; cmp ecx, edx; jne` (Action 0x451a00) is `m_month < g_startMonth || m_month != g_startMonth`; its
  `mov edx, [g_startMonth]; cmp eax, edx; jl ..; jne ..` (CanTransfer 0x465da0, MATCH before) is `if (mo < g) ..; if (mo == g)`.
  Proof by force: `sben:33:2:1` (the B20 reload web of g_startMonth kept) gives the 626 bytes.
* **A constant cached "for two stores only"** (`mov eax, 0; mov [v], eax; ..; mov [v], eax` with immediates at the later stores) is
  the same filter: the constant's first-round node found no register (the IAT pointer popped first and took the last one), its
  region webs are block-local, the web with two stores is kept and the one-store webs become immediates (CMenu::Init 0x4ad510).
* **RegForTemp and the fuser interact.** `inc [v]` against `mov r, [v]; inc r; mov [v], r` in the second of two twin loops
  (FindContactInSector 0x4c9c60) was read as a saturation fact; the cause is one level down: the split triple is fused only when
  it is still adjacent after scheduling, and it stays adjacent when the neighbouring rotation temp took the SAME register as the
  splitter's temp (a dependence, so the scheduler cannot interleave). With the rotation in sh3.exe's phase (`cur:301:edx`: same
  size, 3 raw bytes) the copy uses edx, is issued between the load and the `inc`, and the triple survives. The phase itself was a
  merged tail (item 177).

**New forces in `ilpatch.py` (node fields, for "what did sh3.exe's compile have"):** `ben:SYM:VAL[:NTH]` sets the benefit at the
NTH pop of a node of symbol SYM (0x10782a4d), `sben:SYM:VAL[:NTH]` at the short-web filter (0x10782b10; NTH counts every node of the
symbol that passes it, first-round nodes included), `pri:SYM:DELTA[:NTH]` adds to the priority of the NTH first-round node of the
symbol when the list is built (0x1078482f; node order = node index, table 0x108807b8). They chain with `--col`. Verified: `sben`
on Action (MATCH), `pri` on DrawPlayerName (MATCH), `ben` on FindContactInSector (original size) and on CMenu::Init with the
second store (122 -> 6 raw bytes).

## The early block layout is a reverse postorder; what one node force said on 19 more functions (2026-11-15, fableX3; debugger + disassembly of a copy, `c2layout.py`, `c2ben.py`, `nodesweep.py`)

**The early layout pass, exact.** The first driver call 0x10760539 (function object in ebx inside it) runs about ten sub-passes
before the optimizer. Stopping behind each one (`c2layout.py TU ADDR MARK..`) shows that the block order changes at exactly one
place: 0x10763111, called at 0x107606a2, with its input made by 0x1075e255 -> 0x1075c6af just before.
* 0x1075c6af (esi = the block list record at func+8: `+0` first block, `+4` last, `+8` head of the order list, `+0xc` its tail) is
  an iterative depth-first walk from the entry block: clear bit 0 of every block's `+0x18`; a block's `+0x14` is the cursor into
  its successor edge list (`+0xc`; edge `+0` next, `+0xc` target), `+0x10` the DFS parent; an unmarked successor is entered at
  once, a marked one is skipped; when the cursor runs out the block is appended to the order list (`+0x10` reused as the link):
  a **postorder**. 0x1075e255 then deletes the blocks the walk never marked.
* 0x10763111 walks that list from its head and pushes every block at the FRONT of the function's block list (0x107630b0
  relinks the IL between the blocks' `0x1a` markers): the layout is the **reverse postorder**, successors visited in edge-list
  order (the first listed successor's own subtree comes LAST; a join reachable from both comes behind both).
* Consequences, all measured before (codegen-recipes item 162 "the early layout pass") and now derived: a jump target lies
  behind its last jump "whatever precedes it" (a reverse postorder is a topological order of everything but loop back edges);
  the last compared case of a switch follows the compare chain; a dead later `goto` still pulls the block (the edge exists when
  the walk runs).
* **So a block that lies in front of a block that jumps to it, with no loop between them, was not placed by this pass with
  that jump in the CFG.** Two reserved DIFFs have exactly this shape and are therefore NOT reachable by reordering source
  statements, gotos, labels or case order (every one of those is seen by the walk):
  * PageAudioSettings Message 0x454050: the `back` code (0x4541aa) lies between the dispatch and the apply case, and apply
    ends with `je 0x4541aa` / `jmp 0x4541aa`. Measured again: the back code written twice or through a `__forceinline` helper
    gives sh3.exe's layout with a second mode test (908 bytes: c2 merges the two `Open` call blocks crosswise and keeps both
    tests; inlining runs before the merge); a loop with `id = 0x6d00001c; continue` is not threaded through the switch (924);
    a dead `if (msg != BUTTON_RELEASED) goto apply;` behind the back code (a cycle through `back`, so the apply -> back jump
    would be a back edge) makes the values loop-carried (912, registers change).
  * gameinfo EvolvePlayerRank 0x4e3290: the block `xor esi,esi; jmp 0x4e32c1` (patrol = 0 on the else edge of the second
    `inCareer` test) lies BEHIND the block it jumps to, directly behind the first block that ends in an unconditional `jmp`.
    That is the place of a block made after the layout (an edge split). It is not the colourer's edge reload (`ben:` /
    `pri:` on patrol's node give 258 / 248, never 254) and not a source `else` (every else / ternary form is threaded: 244 /
    246 bytes); which pass sinks `patrol = 0` onto the edge in sh3.exe's compile is open.

**Colourer facts used or corrected this round** (all read from `c2col.py --blocks` / `c2ben.py`, checked by a force):
* **What R counts.** R of a block is the population count (0x10782133) of the set of nodes referenced in it. Counted are
  variables, optimizer temps AND the immediate constants that are nodes: an integer immediate that occurs at least twice in
  the function outside `add esp` is a kind-13 node (`#0 k13`; DrawPlayerName: `$0` 21 references, `$5`, `$3f800000`), and it
  counts in every block where it occurs. Float constants (`fmul [mem]`) do not count in the integer class.
* **A value that is only pushed is no candidate** (DrawPlayerName's `color`: two `push` in two blocks, no node; it gets a
  register from the push splitter instead, in whatever register is free). A call result kept in a local and pushed once IS a
  node with two references (`slot = f(); g(slot)`: n9, savings 4), so such a local adds 1 to R of its block; the same value
  nested in the argument list is a tree temp and does not.
* **Nodes that found no register in the first round are re-made** (the `NEW` lines behind the last first-round `PICK`) and
  popped again with eax / ecx / edx available across calls; every caller-save store / reload pseudo instruction (0x26b / 0x26a)
  costs 2 x W, and it shows as a `*:0` item of the block that holds it. The reload sits in the block behind the last call, so
  **a statement duplicated into two identical arms behind that call carries two reloads** although c2 merges the arms later.
  PickBoatName 0x45c7f0: i's re-made node was 2 + 4 + 8 - 2 - 4 - 4 - 4 = 0 with the identical-arms device (skipped, then
  split: the stores came out in the other order) and is 4 without it.
* **A coloured node can be "too early".** PageShell Action 0x4119a0: the ternary temp t731 (`m_0c = (k < n - 1 || rem == 0) ?
  max : rem`, priority 176 = 32 + 32 + 112) pops before `id` (#10, 114). When `id` takes ebp, j's whole web has no register
  left and is split; its innermost web (n94, priority 256) then pops, and it takes eax or edx by what is left. sh3.exe has j
  in edx and the ternary in eax: t731 must pop BEHIND that split (`pri:731:-63` and `ben:731:-1:0` are MATCH; -61 is not).
  So the missing fact is t731 <= 113 or `id` >= 177; the store block has R = 7 (t731, both induction pointers, their two
  step constants, `this`, slot), and no source form was found that changes it (table in diff_classes.md).

**Where the callee-saved saves are made.** The save / restore pseudo instructions are opcodes 0xba / 0xb9 (`esp <- reg, esp`
/ `reg, esp <- esp`). They do not exist at the `local` stop (0x107b0037) and all exist at 0x107b003e: save placement is part of
the local pass 0x10774f92, behind RegForTemp. 0xba is made at 0x10776e97 (allocator 0x10776e0e), 0xb9 at 0x10776edc.

**Save placement (shrink-wrap), decoded by static reading of a copy (a reader agent; NOT yet traced under the debugger).**
Driver 0x107952ef (called at 0x107752ee; eligibility 0x107758f4), register ids 4 = ebx, 6 = ebp, 7 = esi, 8 = edi. No
weights, loop depths or `+0x54` sets are used; block `+0x24` = USE then NEED, `+0x28` / `+0x2c` the backward / forward sets,
`+0x90` / `+0x94` dominator / post-dominator bit sets.
```
USE[b]  = callee-saved registers named by any operand of b's real instructions (0x107a2b03 / 0x107a26dd)
repeat
  FWD[b]  = USE[b] | OR FWD[preds]          BWD[b] = USE[b] | OR BWD[succs]          (0x107a2a17 / 0x107a2a67, to a fixpoint)
  NEED[b] = FWD[b] & BWD[b]                 (on some path a use lies before b or in b, AND on some path one lies in or behind b)
  save point of r    = a block that needs r while no predecessor does (or the edge from a predecessor that does not)
  restore point of r = a block that needs r while no successor does (or the edge into a successor that does not)   (0x107a2ab8)
  several save points (0x107ad13d): r is added to USE of the last block in reverse postorder that dominates them all
  several restore points (0x107ab5c9): shared through one new block in front of their first common post-dominator when
     they all flow straight into it, otherwise r is forced into the restore blocks / their other successors / that post-dominator
until nothing changes
nesting (0x107a2d7d): for two registers P, Q with a save each: if Q is not needed at P's save block but is needed at P's
  restore block, Q's save moves to P's save block (0x107a8071); the mirror case merges the restores (0x107a2f26)
emit r = 8 down to 4: 0xba at the start of the save block, 0xb9 in front of the restore block's terminator
```
One save point's pushes therefore come out ebx, ebp, esi, edi; "the pushes move to the join" and "a register first used behind
a join goes to the entry" (codegen-recipes items 120 / 123) are the common-dominator step. **PageEffects OnEvent 0x46c160 read
with it:** ours has USE(esi) from the FindByID block on; sh3.exe saves esi with ebx / ebp in the `ev->m_44` block and pops it on
both early exits. The rule gives that shape only (a) when an operand of the m_44 block names esi while the pass runs (an
instruction a later pass deletes: the reader's guess, not verified), or (b) through the nesting step, when esi is still needed
in the block where ebx is restored and not in ebx's save block. Breakpoints for the next trace: 0x107955f1 (USE in every
block's `+0x24`), 0x107a285c (NEED / FWD / BWD per round), 0x107a28f1 (save / restore lists), 0x107a8071 (save hoist).

## Save placement, traced; late merging of duplicated code; what "only pushed" means (2026-11-15, fableX4; debugger, `c2save.py`, `use:` force)

**Save placement under the debugger (`c2save.py TU ADDR [--il]`, checked on PageEffects OnEvent 0x46c160).** fableX3's static
reading above holds in outline; the trace adds the exact steps and corrects three points. Register bits are `1 << id`
(ebx 0x10, ebp 0x40, esi 0x80, edi 0x100) in the block fields `+0x24` (USE, then NEED), `+0x28` (BWD), `+0x2c` (FWD).
* **USE (0x107a2b03 -> 0x107a26dd per real instruction).** Every kind-1 operand of both operand lists whose LOCATION
  register is callee-saved sets its bit; a kind-0xb operand (the register set of a call pseudo operand) adds every callee-saved
  register in its set. A block with a loop record (`+0x9c`) also ORs its USE into the `+0x14` block of every record on the
  record's `+8` chain (the enclosing loops; empty for a single loop). Nothing else: no weights, no `+0x54`.
* **One round (driver loop 0x107a2801 .. 0x107a2bd5):** USE is copied to FWD and BWD, 0x107a2a17 / 0x107a2a67 propagate them in
  ONE pass over the block list (not a fixpoint; unvisited predecessors take a side path), NEED = FWD & BWD is written back to
  `+0x24`, 0x107a2ab8 builds one save list and one restore list per register (records `{next, block, -, edge}`), then per
  register: several save points, or one on an edge -> 0x107ad13d; several restore points -> 0x107ab5c9. A round that changed a
  block's `+0x24` is followed by another; **the forced bits stay** (the next round starts from the enlarged `+0x24`).
* **Restore points, exact (0x107a2ab8).** A block that needs r and has a successor that does not gives an EDGE record, except
  that a successor with a single predecessor gives a BLOCK record for that successor (OnEvent: `B13 B12->B20 B11->B20 B10->B20`
  for ebx in round 1; the x87 pop blocks B18 / B19 are block records). Saves are the mirror image (0x1074a88d: a predecessor with
  one successor gives a block record, else an edge record, or 0x10733f1c when the predecessor is the layout neighbour).
* **Several restore points, exact (0x107ab5c9).** P = the first block (in the order list) that post-dominates every restore
  point. If every restore point flows straight into P (an edge into P, or a block whose only successor is P) and P has MORE
  predecessors than there are restore points, the flag F[r] is set when the block laid out in front of P ends in an
  unconditional branch / return, or is itself one of r's restore blocks: the restores will share a new block in front of P and
  nothing is forced. Otherwise (F clear) r is forced into every restore block, then into every successor of a restore block
  other than P that lacks it; only when that changed nothing r is forced into P itself. (**Correction:** not "the restore
  blocks / their other successors / that post-dominator" at once: P is the last resort, and it is what puts a register's
  `pop` into the return block when every predecessor of that block needs it: edi in OnEvent, round 3.)
* **The shared restore blocks (0x107a2c38, after the last round).** Registers with a flagged list are sorted so that a register
  whose save block dominates the others' comes first (equal save blocks swap: ebp, ebx, esi in OnEvent), and each gets a new
  block (0x1074c967) in front of P, or in front of the block made for an earlier register whose save block dominates its own:
  the chain `pop esi` -> `pop ebp` -> `pop ebx`. A new block's NEED is (target's NEED & first source's NEED) | r.
* **Nesting (0x107a2d7d), as read by fableX3 and confirmed in the code:** for registers P, Q with one save and one restore
  each: Q not needed at P's save block but needed at P's restore block -> Q's save record becomes P's; the mirror case moves Q's
  restore. **It does not fire in OnEvent** because esi is not needed in ebx's (new) restore block; it is not the mechanism of
  sh3.exe's shape there.
* **OnEvent 0x46c160, the one missing fact.** Ours: USE(esi) starts in the FindByID block (B12); save point B12; restore points
  `B17 B19 B18 B12->B20`, flagged in round 1. **`use:10:esi` (new ilpatch force: OR a register into USE of block 10, the
  `ev->m_44` block) is MATCH**, `use:11:esi` (the `parent` block) leaves 10 bytes. So sh3.exe's compile had esi in NEED of the
  m_44 block, and since the `push esi` is the LAST instruction issued there (a push lands just in front of the first instruction
  that names its register) no instruction of that block named esi: the bit was forced. The only forcing path that ends in an
  EARLIER block is 0x107ad13d (several save points -> their common dominator): besides B12, a block reached from the false
  edges of the m_44 / parent tests needed esi when the pass ran. Our IL has no such block (those edges go straight to the
  return block, whose 11 predecessors keep F set). A source form for it was not found (table in diff_classes.md).

**New force:** `use:B:REG` in `ilpatch.py` (0x107955f1, block index as `c2save.py` prints it). `c2save.py` prints USE per block
(with predecessors / successors, loop records, `--il` the block's instructions), NEED per round, the save / restore point lists
per round (0x107a28f1), the calls of 0x107ab5c9, the 0xba / 0xb9 pseudo instructions made and the final block list with the
new blocks.

**A block that lies in FRONT of a block that jumps to it is a late merge of code the source has twice.** fableX3 showed that
the early layout (a reverse postorder) cannot produce it and left the pass open. It is the identical-tail merge that runs
behind register allocation and behind save placement (the pass of codegen-recipes item 147): it also merges blocks that END
IN A CONDITIONAL JUMP when both copies have the same successors and the same jump sense, working backwards from the common
join, so a whole duplicated `if (c) { A; break; } B; break;` disappears into its twin and leaves one `jmp` (and one `je` per
earlier exit) to the twin's first instruction. Which copy survives was measured on the 16 combinations of four spellings per
copy, not read from the code: with the arm written as an early exit (`{ A; break; }` then `B; break;`) in BOTH copies the
first copy in layout order keeps its code (4 of 4 such combinations, MATCH); with `if / else` in the second copy the two
`Open` blocks merge crosswise and both tests stay (908 bytes, 8 combinations); with `if / else` in the first copy and the
early exit in the second the first copy becomes the `jmp` (900 bytes, 4 combinations). The merge pass itself was not located.
PageAudioSettings Message 0x454050 is MATCH with the back code written out a second time at the end of the apply case, both
copies in the early-exit form (codegen-recipes item 182). The merge compares jump SENSE: c2's loop rotation copies the first
header block to the loop bottom with the sense flipped (`jne` into the second test), which is why that copy survives the merge
in every `while` / `for` / `do` spelling. **A loop made by this merge has no aligned head**, because no loop existed when the
padding was decided: MapRuler OnClick 0x4aa800 (`mov ecx,[esi+4]; jmp head`, head at 0x19 unpadded). A flag loop (`while
(more)`, the flag threaded away) gives the unrotated `jmp head` loop but WITH the 7 bytes of padding (93 bytes); the first step
written out in front of that flag loop gives two unflipped copies of the test, the late merge folds the loop into the first
step, and the padding is gone: MATCH (86 bytes; FITTED, pinned, no natural spelling found among 21 loop forms).

**Threading relocates the arm it threads to.** gameinfo EvolvePlayerRank 0x4e3290: with the three `inCareer` tests written as
ternary / ternary / if (or ternary / if-else) c2 threads all three and the merged else arm (`xor ebp,ebp; xor esi,esi; jmp`)
lands exactly where sh3.exe's `xor esi,esi; jmp` block lies (behind the first rank block's `jmp`, in front of the reload
block of g_PlayerRank): an arm reached only by threaded jumps is re-placed behind the next unconditional jump, so that block
is not "made after the layout" by an unknown pass, it is the else arm of a test that was threaded into `if (inCareer)`.
What sh3.exe has on top is the FIRST ternary left alone (its `xor ebp,ebp` inline, `test bl,bl` twice in a row). In our IL
the ternary stays a late-expanded question op (its arms carry the block number of the statement) only while a live statement
stands between it and the next test (`patrol = 0` in the current source); every form with an empty join is threaded (246
bytes; 33 forms this round). Which statement stood there in sh3.exe's source and left no code is open.

**"A value that is only pushed is no candidate" (fableX3, unverified) is the benefit rule, not a rule about pushes.**
Probe (`c2col.py` on five functions): a PARAMETER referenced once in each arm of an if / else gets no coloured node whether
the references are pushes or a store and an add (a first-round node of a parameter starts with -2W for its entry load, so
2 x 0.5W + 2 x 0.5W - 2W = 0); the same parameter pushed twice in ONE block is a node (benefit 2, callee-saved register), pushed
and tested is a node, and a LOCAL that is defined once and pushed in two blocks is a node (benefit 6: the definition counts as
a use). So DrawPlayerName's `color` is no node because it is a parameter with one reference per arm.

## What survives the optimizer and is invisible in the listing (2026-11-15, fableX5; `c2save.py`, `c2sched.py`, the `sch:` force)

Three source facts were found that reach the back end, change a decision there and leave no instruction of their own
(codegen-recipes item 184):

* **A `return` statement is a block.** Every `return` keeps its own return block through the optimizer (statements in front of
  it that have no effect are removed, the block is not), the save-placement pass 0x107952ef runs on that CFG, and the late
  identical-tail merge folds the blocks afterwards. OnEvent 0x46c160: the block that fableX4's `use:10:esi` asked for is the
  join J of the three false edges made by `return false;` at the end of `if (o) { .. }`. For the register's restore list to be
  unflagged at J (0x107ab5c9: the block laid out in front of the join must not be one of its restore blocks and must not fall
  in from a jump / return), the then-branch needs its own `return` behind the last call. Then r is forced into J, J's other
  predecessors become save points and 0x107ad13d moves the save to their common dominator. What the optimizer does NOT keep:
  an else arm, an initialisation, a ternary or an inline helper that only decides how a value is computed (seven such forms:
  identical bytes).
* **Jump threading compares the condition, and only canonical forms are equal.** `x != 0`, `x`, `!!x`, every integer cast of
  x, `x | 0`, `x * 1`, `x & 0xff` (x a bool), copies of x in other variables: one condition, threaded. `x > 0` (emitted as
  `test / jbe`) and `x & M` with M a no-op mask wider than the type (`0xffff`, `0x1ff`, `0xffffff`; emitted as `test bl, bl /
  je`) are other conditions: the mask is folded only behind the threading pass. EvolvePlayerRank 0x4e3290 has such a test
  (first of three on `inCareer`).
* **The late merge compares registers, so RegForTemp's rotation decides how far two copies merge**, and the merge runs
  before the scheduler: a block that the merge splits is scheduled in two pieces. GetUnitTexture 0x4b9260: the four copies of
  the two platform lookups merge up to their argument pushes only when the `g_pSim` loads of the copies got the same register
  (the order of the lookups inside each arm sets the cursor); the pushes of the surviving copy then stand in front of the
  loads because they are in the block in front of the merge point, where the unmerged block had the loads first (memory
  reads outrank pushes).

**The scheduler builds a dependence edge from every store to every later load** of the region (c2sched `-> #n/0`), also for
stores into a local aggregate against loads through an unrelated pointer. A store therefore issues behind a later load only
if the load precedes it in IL order: SelectAttackTarget 0x4c4490 (the vptr store and the last member store of a
`CEarthCoords` copy behind `push esi / push eax` of the next call) is that fact, not a priority; with the edges removed the
priorities c2sched prints give sh3.exe's order exactly (store 8192 against `push esi` 11264 and `push eax` 9216).

## Instruction scheduler 0x1078734c -> 0x107b4da2 (mapped 2026-11-14, parB6; REA on a copy of c2.dll)

Located with a hardware write watch on the `next` field (+0) of an IL instruction met at the rewrite pass
(parB6 s1_watch.py): the only writer after register allocation is 0x107b54c9 in the cycle loop, reached from the
per-function emission driver (0x107b29d4 -> 0x1078734c -> loop 0x107b4da2 -> 0x107b3e1f / 0x107b3e88 (DAG build),
0x107b550a (priorities), 0x107b5338 (cycle loop)). It runs after both register allocators and the local rewrite, so it
sees real registers; the instruction order at the rewrite pass (c2il.py) is the IL order, not the final one.

* **DAG node (one per instruction; plus a head pseudo node):** +0 next (region order), +8 predecessor edges, +0xc successor
  edges (edge: +0 next, +8 from, +0xc to, +0x14 latency word, +0x16 flags), +0x10/+0x14 ready-list links, +0x1c IL
  instruction, +0x20 unscheduled predecessors, +0x22 successor term, +0x28 priority, +0x2c effective priority (the
  ready-list key), +0x30 earliest cycle, +0x34 height, +0x36 **ordinal** (IL order), +0x3a unit, +0x3c flags (1 critical
  path, 2 call-argument chain (0x107b5584: the predecessors of a call/jcc op 0xf/0x16/0x1a7/0x1b3 that feed it), 4 memory
  read, 8 store, 0x10 scheduled, 0x20 region boundary).
* **Height (0x107b550a):** bottom-up, height = max over successors (succ.height + edge latency) + 1. Latencies seen: 0 for
  pure ordering edges, 1 int, 3 x87 arithmetic, 5 fldln2-type, 7 load-use into a call address, 10 imul, ~65-70 fsqrt/fyl2x.
* **Priority** = sum of feature << w (the shift table `*[0x108a7d74]`, read at run time; /O2 /G6 defaults):
  flag 2 << 23, height << 10, successor term << 10, flag 1 << -1 (= 0), flag 4 << 15, flag 8 << 0 (only for a
  destination of class 0x4000), x87 bump << 0. So in practice **prio = 1024 x (height + successors) + 32768 if the
  instruction reads memory (+ 8M for call-argument chains)**. 0x107b4eb0 refreshes +0x2c each cycle: +1 for an x87 node
  0x1082f38b accepts, and when the x87 depth (0x108a7d34 + 0x108a7d38) reaches 8 every ready priority becomes 0 (pure IL
  order).
* **Ready list (0x107b5309):** sorted by +0x2c descending; **a tie goes to the smaller ordinal +0x36** (the new node is
  inserted behind every node with an equal key and an ordinal <= its own). 0x107b4ef4 re-sorts it each cycle.
* **Pick (0x107b4f08, per cycle, up to 3 = word 0x108a7d80):** walk the ready list in order and take every node whose unit
  (callback `[0x108a7d70]` = 0x107b4f78) is not already used in this cycle and below capacity, that passes 0x107b4ece and
  (speed only) 0x107b517f (an AGI-style check for op 0x5f), and whose **earliest cycle <= cycle + max(0, backlog[unit])**.
  Units seen: 0 integer (also the x87 narrowing pseudo op 269, which emits nothing), 2 x87, 4 the multiplier. The backlog
  `0x108a7d90[unit*3]` grows by the issued instruction's busy count (table `[0x108a7db8] + 4 + 12*opcode`) and drops by one
  per cycle: after an `imul` the integer unit runs two cycles "ahead", so integer nodes become eligible two cycles before
  their operands are ready. A successor's earliest cycle = issue cycle + backlog + edge latency.
* **Emission order** = issue order; inside one cycle, ready-list order (priority). A callee-saved `push` is a DAG node of
  its own (op 0xba, chained to the previous push) and is issued when nothing of higher priority is eligible, so it lands just
  before the first instruction that needs it.
* **A scheduling region holds at most 81 nodes (fableB4, 2026-11-15).** A basic block longer than that is cut every 81 IL
  nodes (c2sched prints `REGION .. 82 nodes` = the head pseudo node + 81) and each piece is scheduled on its own: an
  instruction never crosses the cut, heights and successor terms are computed inside the piece. The cut is counted in IL
  nodes, so the op-269 copies (no bytes) move it: in CSunHalo::Render 0x503940 (one block of 190 nodes: four rotated
  corners on the x87 unit, about 60 integer stores of an aggregate initializer) sh3.exe has the first cut behind
  pts[1].y's last x87 node where ours had it two stores later; two more copy nodes in front (a float local split off the
  angle or the radius) move it. Symptom: integer stores that "run ahead" of a long x87 chain stop at one point and the
  next ones appear only behind a later x87 instruction, at the same place in every build of the function.
* **The zero fill of an aggregate initializer is a chain (same pass).** The stores that c1 makes for the members without
  an initializer are `mov [m], zero` nodes that each re-define the zero's register copy (`k2,v482=ebp <- v166=ebp`), so
  they form a dependency chain with heights falling by 2 per store, and every explicit `0.0f` / int 0 store of the same
  web in front of it has an order edge to all of them. An explicit zero is a plain store (height 2 behind the chain).
  The priorities of the first chain stores therefore depend on how many implicit stores follow in the same region, which
  orders them against unrelated stores with a fixed priority (the colour copies of the four vertices, 20 units): with
  `u, v` written and `su, sv` left to the fill sh3.exe's `[78] [b4] [f0]` came two stores late; with `u, v, su, sv` written
  in every vertex (4 implicit stores per vertex) the order is sh3.exe's. The fill of the LAST element is a different
  web (its own `xor r, r`, 4 stores), which shows how many members of the last element had initializers.

**Reading a scheduling DIFF with c2sched.py** (`REGION` per region, `NODE` with priority, height, successor term, flags and
successor latencies with `--nodes`, then per cycle `CYC c ready [#ord:prio:earliest:u<unit>/<backlog> ..] => picked`):
* **Env CTerrainTypes::GetType 0x50b020 (5 bytes):** not a tie. In ours `push edi` and `mov [tv201], ecx` issue in cycle
  22/23, so `mov edi, [esi+4]` (#5, integer unit, backlog 2) is eligible in cycle 24 and the first `fmul [0.001]` (#16,
  x87, earliest 25 = fild cycle 22 + latency 3) is not. sh3.exe's order needs the fmul eligible first, i.e. one cycle less
  of integer backlog before it or one more integer node between `fild` and `push edi`; the integer code before it is
  byte-identical, so the difference is a node that emits no bytes (a 269 narrowing on unit 0) or a different busy count.
  Forms that change the narrowing points (the `(float)` casts) move the x87 code itself; none found.
* **Sea CSeaWaves::Gauss 0x504800 (`pop esi` vs `fxch`):** in cycle 11 `pop esi` (#26, priority 2048, unit 0) loses the
  integer unit to the 269 narrowing of fastcos's result (#10, priority 3072 = height 2 + 1 successor, ready since cycle 9),
  so it issues in cycle 12 behind the `fxch` (#13, priority 157696). sh3.exe's order needs that narrowing node absent or
  later than cycle 11. A double `c`, a double-returning fastcos declaration, `(float)` / `(double)` casts on c and on the
  product, `c * r`, `r *= c`, locals folded or split (parB6 spec_gauss.py): the node stays (it narrows the product's
  operand), nothing moves.
* **SubCmd ExecuteCmd 0x512570 (agent C, report only; item 97 rule 1):** the `fstp` of GetOrderSpeed's result (#4/#7, op
  063, x87 unit) has a latency-0 edge from the call and issues in the call's cycle, so it is emitted right after the call.
  sh3.exe's late store (after the next push / the m_sub reload) means a latency >= 1 between the call and the store, i.e.
  a node between them (an x87 op on the result: the narrowing 269 of a computed double or a value used once more in x87
  code before the store). `(double)GetOrderSpeed(..)`, a double local and a split declaration fold to the same IL.

## Split reloads at an edge: ascending node index (mapped 2026-11-14, parB6)

The reload `mov reg, [home]` of a split value at a region edge starts as an op 0x26a pseudo instruction made by the edge
walk 0x1077c1df (called from the region rewrite 0x1078b93a; 0x1078bb3f): for each control-flow edge it collects the set of
values to reload (or spill) on it, splits the edge into a new block (0x1078f5fb) when needed, and then emits one 0x26a per
bit with the bit iterator 0x107b3786 (ascending). For integer values the bit is the colourer-node index (table
0x10882150[bit] = node), for x87 values the symbol number. The operand rewrite 0x10785eb0 later turns each 0x26a into
`mov` (0x107876c7..0x107876fb). The scheduler then sees independent loads of equal priority and keeps that order (tie to
the ordinal). So **the reloads at an edge come out in ascending colourer-node index**, and node indices are handed out
from the colourer's free list (LIFO of freed nodes) before new ones: c2col.py's `NEW nN` lines give the order directly.

* **MapTools CSubTypeList::Fill 0x4a9d50 (12 bytes):** the three reloads after the `new` block are tv572 (`names[j]`,
  node n5), this (n19), k (n27); sh3.exe has this, k, tv572. this and k are already in sh3.exe's relative order (n19 <
  n27); tv572 got the low index 5 because a node freed earlier sat on the free list when the region pass made its web
  (creation order #258, #256, #4, #3, #5, #6, #96, #1, #393, #572 takes n28..n18, then n5). One more region web made before
  tv572's (or one node fewer freed) gives it a new index above n27, sh3.exe's order: the original has one more split
  (uncoloured) value, or one coalescing fewer, upstream of the loop. A `char *name = names[j]` local (one, all uses) and
  the `&names[j][..]` spellings: worse or identical (parB6 spec_fill.py).

## Where temps come from: tree temps vs optimizer temps (mapped 2026-11-14, parC5; REA on a copy of c2.dll)

Every IL symbol record (0x60 bytes) comes from **0x1075a0c5(al = kind)**, a switch on the kind over free lists and
32-record chunks (0x107603db numbers a new chunk in bulk at +0x1c; freed records keep their number, so temp numbers are
record identities, not creation order). A new temp is **0x1075c327** (kind 3). Hooking the allocator and taking the
caller of 0x1075c327 names the creating pass for every temp (`c2origin.py`; hardware watches with `c2symwatch.py` on
+0x1c / +0x14 / +0x28 / +4 of one record confirmed each step):

| creator (return address) | what | +0x14 | allocator |
|---|---|---|---|
| 0x1075cff5 / 0x1075d6f5 (0x1075d030 / 0x1075d749) | IL building from c1's trees | set | records freed and reused before the function's IL is final |
| 0x107615c6 via 0x10761516, pass **0x107637f3** (under the optimizer 0x1075f923) | **value numbering**: one temp per expression value (kind-15 pool 0x108a79b0, kind set to 3 at 0x107615df). Hash table 0x108829b8 (101 buckets) | 0 | `1076165d` path = an expression's value (the kept CSEs), `107616af` path = operand values |
| 0x1075fc08 -> 0x1075a8b6 (optimizer exit, after 0x1075f950) | frees every value-numbering temp that ended up unused | | |
| 0x1076ac4b, pass **0x1075fd04** (0x1075fcae/0x1075ff4a, still inside the optimizer) | **localize**: an optimizer temp with a single definition and **exactly one use** in the walk's scope becomes a NEW tree temp (+0x14 = the defining instruction, +0x34 = 1); the use operand is rewritten | set | |
| 0x1075f00f (+0x14 written at 0x1075f04e), lowering 0x10776ae5 / 0x10777206 / 0x10778e9f | operand temps of the lowering: push arguments, call/vtable addresses, bases, a float copied through an integer register | set | |
| 0x1072b9fd (switch lowering **0x1072b9cc**, pass 0x10770532) | the switch value: `t = expr`, then the compare/`dec` chain or the jump table on t | **0** | always a colourer candidate |
| 0x10757549, 0x10769fe4, 0x1075f381 | setcc lowering (`sete cl` / `lea ecx,[ecx+ecx-1]` style ternaries), other lowering temps | set | |

**Localize 0x1075fd04 (the deciding test).** It walks instructions with two bit sets: the temps already used once
(+0x58/+0x5c of the symbol = that use's instruction and operand) and the temps used again or live on. For a definition
`t = expr` with t kind 3, +0x14 == 0 and flag +7 bit 2 clear, 0x1076ab55 returns t's web when it is in both sets with
one recorded use; 0x1076abe8 then refuses when the use instruction is a call/branch kind (instruction kind byte 0xe, 0xf,
0x10, 0x12..0x15), when the use is op 0x263 of type class 5, when the definition is an intrinsic 0x553/0x554, or when
one of the definition's source operands is modified between the definition and the use (0x1079f522). Otherwise t is
replaced by a tree temp. So:

* **A value used twice (no call or aliasing store between) is a colourer candidate**; used once it is a tree temp
  (RegForTemp, round-robin cursor). Measured on probes (`c2il.py`): `if (a == 1 || a == 2)` -> CSE candidate (the
  compare chain uses it twice); `G2(a, a)` -> candidate (two pushes, one block); `GF(f, f)` with a float member -> no CSE
  at all, two lowering temps (the second load becomes `mov ecx,eax` only after allocation); `G(a); if (a == 3)` -> two
  values (the call kills it; the compare reads memory directly); `if (x == 1 || x == 2)` on a local `x = a` -> the
  local is a kind-4 candidate; a switch value -> always a candidate.
* A loaded value is a tree temp in one compile and a candidate in another only if its **use count** differs (a second
  read of the same expression with nothing between that kills it), or the single use sits after a store/clobber of the
  load's base (the 0x1079f522 refusal keeps the optimizer temp), or the value goes through the switch lowering.
* Not a lever: casts, `volatile` (memory operands instead), reference/pointer/accessor spellings of the same member
  (same value number), `?:` / `!` / `!= 0` / `|` forms of a compare pair, inline helpers taking the value (the inline
  parameter is again a value with two uses).

**Reading the targets with the rule.**
* **CAttackTask::Attack 0x4c2440:** sh3.exe's register sequence fits exactly one extra rotation pick before each arm of
  case 2 (start cursor ecx at 0x64 and again at 0xb5; everything later is the same two steps ahead: ForwardMessage eax/edx,
  Reset eax, case 0 edx), i.e. both webs of the m_n08 pair (`mov eax,[esi+8]; cmp eax,0xa8; je; cmp eax,0xa9`) are
  rotation temps in sh3.exe while ours are one candidate v363 (two webs, coloured eax without moving the cursor). The
  switch value v422 is a candidate in both (switch lowering). A rotation temp that feeds two compares needs a value
  with two uses that localize nevertheless turned into a tree temp, which the test above does not allow; 22 source
  forms of the pair (locals, references, accessors, inline helpers, nested ifs, switch, bool locals, `?:`, `!`, `|`,
  casts, `this[0]`, volatile) keep one candidate (`build/parC5` probes, deleted). Not solved.
* **FindContactInSector 0x4c9c60:** the m_kind pair (`[esi+0x11c]` compared with 2 and 1) is the same shape (v245 /
  v283 candidates in both loops); the per-loop pick counts (7 and 7) do not involve it. Not solved.
* **WaterObject SetupShaders 0x5022c0 (agent B):** `c[12][3] = m_foam->m_14` is a float copied through an integer
  register, i.e. a lowering operand temp (t549, single use) in ours; c2-internals' reading (sh3.exe's pick = edx with
  the cursor unmoved) needs it to be a candidate: the value must have a second use or a store between its read and its
  single use. Measured on a copy: a `float *c12` pointer for the four stores, the m_14 store first, and float locals
  read early (these become x87 values: 48-358 byte diffs) do not give it; untested: a second consumer of the same
  value (`c[a][b] = c[12][3] = m_foam->m_14`-type chains) if sh3.exe has one.
* **Game.cpp CGame::Activate (agent A):** the vtable / KillTimer hWnd load is single-use in every spelling measured so far,
  hence a tree temp; to be a candidate it needs a second read of the same value with no call between (the calls in
  between kill the value, so the two KillTimer/SetTimer hWnd reads can never share one).

## Commutative operand sort: 0x1075cc68 / 0x1075d908 -> 0x1076a2f3 (mapped 2026-11-15, fable1; watchpoints + disassembly of a copy)

Where the `[base+index]` order of a `lea` / memory operand and the association of `a + b + c` come from.

* **Where.** Late in the global optimizer (pass 0x1075da90, called from 0x1075f8f4 / 0x1075f972) every instruction is
  rebuilt as a tree and simplified (0x1075cfd0: 0x1075d200 to a tree, 0x1075cf0c / 0x1075d60c / 0x1075de34 with the
  phase global 0x108a96b8 = 1, 2, 3, back through 0x1075d6ad). 0x1075cc68 (from 0x1075cf0c) and its twin 0x1075d908
  (from 0x1075d89a, the last one; it recurses into the defining instructions of tree temps) store a key in each source
  operand's +0x10 and, when the opcode is commutative, sort the source list.
* **Which opcodes.** Byte table 0x1075cd24 (copy at 0x1075eec0), index opcode - 0x278: sorted are 0x278 (add), 0x27a
  (mul), 0x27d, 0x27e, 0x27f, 0x289, 0x28a. 0x279 (sub) is not.
* **Sort.** 0x1076a2f3 (eax = list head, stack = comparator) is a bottom-up merge sort of the list linked through +0;
  merge step 0x1076a2aa; comparator 0x1076a394 (`mov eax,[ecx+0x10]; mov ecx,[edx+0x10]; cmp eax,ecx; jb -> 1`,
  else `sete dl; dec edx` = 0 / -1). Result: **unsigned key descending, stable.**
* **Key (0x1075d388), hash16 (0x1075d54e, switch on the kind byte):**
  * immediates (kinds 7..9): high word 0, so always last;
  * variable / temp (kinds 1, 2) whose symbol has no defining instruction: `0x10000 | h`, `h = (n << 6) & 0xffff` when
    the symbol kind byte (sym+4) is 3 (optimizer temps: CSE values, induction temps), else a 16-bit rotate-left by 5 of
    `(n >> 16) ^ (n & 0xffff)` (= `n * 32` for n < 0x800); n = sym+0x1c;
  * memory operand (kinds 5, 6): `0x10000 | ((fold16(disp) + word[op+4] - 0x24a + (h(base) << 8)) & 0xffff)`; of the
    base only `(n & 3) << 14` (kind 3) or `(n & 7) << 13` survives the shift, the index and the operand's symbol do not
    enter. word[op+4] was 0x252 at every site measured (+8);
  * a nested node (kind 0 or >= 13): `((depth-like byte << 8 | size-like byte) << 16) | hash`, hash = sum over the
    sources of `(child key & 0xffff) << (i & 7)` + opcode - 0x24a: always >= 0x01010000, before every leaf;
  * a temp with a defining instruction, or a memory operand whose base is one: the key of the defining node (0x1075cc68
    takes it only when the node's byte +0x16 is 2, else 0; 0x1075d908 recurses), so a load through a single-use address
    goes first.
* **Use.** The address-mode pass right after (0x10773108, per instruction 0x1077302c(instr, 0, 0, 0)) walks an add tree
  with a base slot and an index slot: for `t = add a, b` with two register operands the first becomes the base, the
  second the index (`switchD caseD_1/2`); a memory first operand is loaded into a new tree temp (0x10799776) that then is
  the base. The emitted `lea r,[base+index]` / `[base+index+disp]` keeps that order. Nothing later reorders it.
* **Verified.** `c2keys.py` on PageTorpedo Action prints `mem disp 0 w4 252 base #922 key 00018008 | #1440 key 00016800`
  for each `[m_tubes] + i*0x38` (memory first: `[eax+ebx]`); `ilpatch2.py --stop pre opswap:..` on the three adds gives
  sh3.exe's bytes; the same swap at the `opt` stop changes nothing (sorted again). With one more inlined predicate
  before the site the base is #923 (key 0x1c008), with two #924 (0x10008 < 0x16a40 of the induction temp, now #1449: induction temp first = MATCH).
* **Consequences.** The order is a function of temp numbers: `(base number & 3)` against `(other number << 6) & 0xffff`
  for memory + temp, `(n << 6) & 0xffff` against each other for two optimizer temps (wraps every 1024 temps). So it is
  decided by the count of temps created earlier in the function (inlined calls, extra loops, CSE values), never by
  spelling: codegen-recipes items 72, 94 and 148.

## The late cross-jump, located: 0x107b6ddd / 0x107b719a under the branch peephole 0x10775ec7 (2026-11-18, fableS17; hardware watch + disassembly of a copy, `xjtrace.py`)

fableX4 ("late merging of duplicated code") measured the pass from outside and left it unlocated. A hardware write watch on the
`next` / `prev` fields of one IL instruction from the `local` stop on (`ilwatch.py`) names it: the unlink is at 0x1075132e.

* **Driver.** 0x107b211d (called at 0x107b48e2, from the per-function emission driver behind the scheduler) calls the sweep
  0x10775ec7 and repeats it while it returned "changed", at most 16 more times (`inc ebx / cmp ebx, 0x10`). The sweep walks the
  instructions in layout order and dispatches on the kind byte (table 0x107b2110 / 0x107b1f90). For a `jmp L` it calls
  **0x107b6ddd(jmp)** at 0x107b6c94, only when the sweep's phase argument is 2, and when that returns 0 the plain form
  **0x107b719a(jmp)**.
* **Regions.** 0x107b6f94(eax = start, stack = stop) walks backwards over `prev` (+0x10), at most 30 instructions, and ends at a
  kind 0x17 (unless op 0x2d0) / 0x18 / 0x1a / 0x10 instruction, at the stop instruction, or at a branch (kind 0x12) when the
  per-function flag `[0x108a9208]` is set (bit 23 of the function's option word, written at 0x10774e90: set in every /O2
  function seen); the branch is then the region's first node. Region A = the walk from the jump, region B = the walk from L's
  label instruction (`[label + 0x33]`). An empty region ends the attempt.
* **Match.** Both regions get the scheduler's dependence DAG (0x107b3e88, then 0x107b6cb6 / 0x107b6ef5 on the node lists).
  Loop: every node of B's list of nodes WITHOUT a remaining successor is compared with every such node of A (labels, kind
  0x1b, are skipped) by **0x107b6bf8**: same opcode, same kind, bit 0x04 of byte +9 and the low 12 bits of word +0xa equal,
  both operand lists equal (0x10788427 -> 0x1078755c per operand: kind, type word +0xa, then by kind: a temp / register by its
  location +0x1c; a memory operand (0x107aad39) by +0x2c, the displacement +0x30, flag byte +0x14 & 0xf, flag byte +0x15 & 7,
  base and index; an immediate by +0x18). An equal pair is unlinked and relinked at the END of its region (0x1075126c ..
  0x1075138f), both are taken out of the DAGs (which frees new sinks), and the scan starts again. When at least one pair was
  found (0x10751394) a label is made in front of B's shared tail (0x107972a7), the jump is retargeted (0x1075f0c1) and A's
  copies are deleted (0x1079724c).
* **The plain form 0x107b719a:** the real instruction in front of the jump against the one in front of L (0x1075ef05), both
  kind 0x0d with operands, opcode not 0x26d, equal by 0x1078755c.
* **Consequences (each seen in `xjtrace.py` on menucontrols `UpdateScroll`).** (1) The host of shared code is always the block
  that lies in front of L; two blocks that both JUMP to L are never merged with each other. (2) The match is on DAG sinks,
  not on the textual tail: a host `pos = 0; mode = 0;` shares `pos = 0` with a jumping block `pos = 0`, and the host's stores
  come out exchanged. (3) An instruction with a dependant behind it in its region is no sink: a store through a pointer or
  reference LOCAL is ordered against every later store of the region by the DAG builder (it may alias), so it is not shared
  (`float& pos = s->pos; .. pos = 0; s->mode = 0;` keeps `mov [pos]` in front of `mov [mode]` and out of the merge: the
  MATCH of `UpdateScroll`, codegen-recipes item 206). (4) Jumps are visited in layout order; the first jumping block with a
  match takes it and later ones see the new label inside B.
* Not this pass: a jump BACK into the `cmp` / `jcc` of an earlier twin (PageTorpedo `Message` 0x40f1fa / 0x40f288): the
  earlier copy there keeps a register compare `mov edx, [m] / cmp ecx, edx` that the merge needs, so that merge is made on
  the IL in front of the instruction selection (codegen-recipes item 35, still open).

## The unroll walk and the IL rebuild: 0x107a506a / 0x1073bea5 inside the global optimizer (2026-11-18, fableS18; `c2origin.py` set difference + disassembly of a copy, `looptrace.py` / `rebuilt.py` / `nounroll.py`)

* **Where.** In the global optimizer, in front of value numbering: `0x10763204 push ebp / call 0x10766b70 / test eax, eax /
  jne 0x107a4dd9`. The gate 0x10766b70 returns 0 when `[[0x10883370] + 0x1f0] & 4`, when `[0x108a87d4] == 1` (the
  profile-guided mode word, a copy of `[0x108a87d8]`), when `[0x108b0258] != 0`, when `[0x108a9208] == 0` or when the
  function has no loop list (`[arg + 0xc]`). Behind the gate 0x107a4dd9 calls 0x107a51d7 and 0x107a4f2d; that one runs
  the walk 0x107a506a (`edx` = the loop list, recursion over children `[loop + 4]` and siblings `[loop]`) and, when the
  walk returns nonzero (0x107a4f63), jumps to 0x1073bea5.
* **Per loop (0x107a4f75 .. 0x107a5049).** The classifier 0x107a509a (reads the loop flags `[loop + 0x4c]`: bit 1 = a loop
  with its test at the top, i.e. `for` / `while`) returns a class at 0x107a4fed; classes 1 .. 4 go through the jump table
  0x1074c690: 1 -> 0x1073bda5 (calls 0x1073bc68), 2 -> 0x1074c65f (calls 0x1074cfac), 3 / 4 -> 0x107d571c / 0x107d577d;
  the result is or-ed into the walk's result. Seen: 1 = counted `for` / `while`, 2 = pointer count-down `for`, 5 = a
  `return` inside or a variant bound, 14 = a loop with a child loop, 15 = `do .. while` / `goto` loop.
  Decoded (fableS19): `[loop + 0x4c]` bit 0 -> 12 (set at 0x10721e98 for a loop whose exit branch has no compare
  operand and an opcode other than 0x298), bit 2 -> 13 (0x107991ec: a block of the loop with word +0xa8 != 0, only in
  functions flagged 0x40000 at +0x8c), `[loop + 4]` (a child) -> 14, bit 1 clear -> 15; then the counted-loop
  recognizer on the loop's conditional branch (0x107481fb: kind 0x12 with a compare, condition nibble not 2; 0x1073b525:
  `cmp [branch + 0x10], iv`, the induction variable must be the test's FIRST operand) -> 1, else 0x10748566 -> 2 or 5.
  So `for (k = a; n > k; k++)` is class 5 with the code of `k < n` (codegen-recipes item 208).
* **Class 1 (0x1073bc68 -> 0x1073bbbc).** 0x1074c448 walks the loop's instructions: the legality test 0x1074c534 fails the
  loop on an instruction of kind 0x0f (a call), 0x10, 0x14, 0x18, on ops 0x26d and (through further tests) 0x266 / 0x29e
  and kind 0x16, and when 0x1075a848(ins, 1) is nonzero; otherwise it counts blocks, stores, loads, a size, tuples and a
  total N. The decision 0x1073bbbc returns the unroll factor (measured: trip count 12 -> 6, 8 -> 8,
  unknown -> 4; the search over divisors at 0x10713d05 is not fully decoded); 0 when N > 0x80, when stores != 0 and loads == 0, when stores == loads, when the trip
  count is unknown and N > 0x32, when blocks >= 0x10. Factor > 0 -> 0x1073c403 (the transformation; a loop with an
  unknown trip count comes out of it rolled) and the walk's result is 1.
* **The rebuild (0x1073bea5 -> 0x107a4ea9).** Clears per-block and per-instruction marks (0x107a5107 .. 0x107a5121), then
  for every instruction of the function `call 0x1075da44` (the loop 0x1073beef .. 0x1073bf1f; `[0x108a9114]` = the
  current line): the IL is built again from trees, single-use temps sunk into their users (the `*` marks of an
  `ilpatch.py` dump at a stop behind the walk). A nested call whose result is used once becomes a child of its user's
  tree; value numbering then orders a call tree as function address, object, arguments, so `p->f(g())` loads `p` once in
  front of `g()`. Without the rebuild the builder's first order stands: `[vptr chain; g(); object chain]`, two loads, the
  second killed by the call. `rebuilt.py`: the rebuild always covers the whole function.
* **Not part of the walk:** the count-down rewrite of a top-tested loop's induction variable (`lea n, [bound - 1] .. dec n /
  jne`); it stays when the classes are forced to 15 at 0x107a4fed (`nounroll.py`), and a `do .. while` with a variable
  bound does not get it.

## A preference that needs a pending round; an uncoloured operand is a temp of the saturation test (2026-11-18, fableS20; debugger, `colwatch.py` / `c2mark.py`, `pri:` forces)

Measured on PageUboat `Message` 0x4602e0 (two variants that differ in one loop's operand order; codegen-recipes item 209);
behaviour read from traces, the code that does it is not decompiled.

* **Preference counts grow per round.** The list at node `+0x38` {register, count} of an uncoloured node is not final
  when the colour loop starts: at every pending round (the region pass 0x1078b2aa over a marker set or over the
  neighbours left without a register) each of its entries goes up by one, and a preference for the register of a
  copy-related node (here `u = lea t + d` with `u` coloured ecx) is ADDED in the first round behind that node's pick,
  not at the pick. Trace of one node over the loop: `[]`, `[esi x1]` .. `[esi x6]` (one step per round), then either
  popped as it is (cost 0 for every register: the first free one of the class list) or, with one more round in between,
  `[ecx x1; esi x7]` (ecx). The sentence in "Register choice" above ("after the pick, every copy-related uncoloured node
  gets a +1 preference") holds for plain copies; a relation through a `lea` / two-address operation shows up at the
  round.
* **Saturation counts an uncoloured operand.** In the test `globals + max(temps) >= limit` (0x10796880), a candidate node
  that is not yet coloured and is an operand of the tuple is one of the tuple's temps: `cmp [t + K], 0` with `K`
  uncoloured has `temps max(0,2)`, `cmp [t + p], 0` with `p` coloured `max(0,1)` and `p` among the globals. So the
  commutative operand sort (above) decides at which pop a loop body saturates, hence when its marker set becomes a
  pending round, hence the preference counts of every node popped later.
* **Use.** A register difference of a short optimizer temp with equal IL and equal pop order: watch the node
  (`colwatch.py`), find the round that is missing or extra (`c2mark.py`), and test the reading with
  `ilpatch.py pri:SYM:DELTA[:NTH]` on the node or on the node whose pick makes the round.

## Tools (re/experiments/c2probe)

| script | what |
|---|---|
| `colwatch.py VARIANT.cpp\|- REAL.cpp FUNCSUB n,n,..` | c2col.py's trace plus WATCH lines: available set, preference list and flags of the chosen nodes whenever they change (which round gives a node its preference) |
| `c2dbg.py` | ctypes debugger: software breakpoints armed when c2.dll is mapped, DR0-3 data watchpoints on all threads, WOW64 |
| `c2trace.py SRC.cpp [flags]` / `--tu REAL.cpp --func SUB` | one line per RegForTemp call: temp, opcode, preference, cursor before->after, busy, interfering, register, how (pref/rot/other); function names at each cursor reset. `--tu` compiles a copy of a real TU with its build.json flags (scratch E:\SH3\build\c2probe\tu) |
| `c2col.py SRC.cpp [--func SUB] [--blocks]` / `--tu REAL.cpp --func SUB` | the global colourer per function: NEW nodes (symbol, kind), BLK (per block R, W, each live node's savings and priority), POP (order: priority, benefit, first-appearance tie, references), PICK (available registers, preferences, cost per register, register taken), skip / no-reg paths. `C2_SCR` sets the --tu scratch dir |
| `c2col.py ... --x87` / `--splits` | the x87 allocator (candidate list, X87 test ST/memory, failing IL op); the split tags, and the region pass: `RGN flow round` per-block gen/kill/flow sets, `RGN use/def` new webs (reload points) and direct memory reads (see the sections above) |
| `c2frame.py SRC.cpp` / `--tu REAL.cpp --func SUB` | the frame packer: packing list (size, weight), groups, final frame offsets (`C2_SCR` for --tu); above 0x80 bytes the group sort (`pre`/`post` lists with keys, replay check, `GROUP` members and offsets; `kr_sort` / `sortkey` importable) |
| `c2sched.py SRC.cpp [--func SUB] [--nodes]` / `--tu REAL.cpp --func SUB` | the list scheduler: the priority shift table and units, per region the DAG (`--nodes`: ordinal, priority, height, successor term, flags, instruction, successor latencies) and per cycle the ready list (`#ord:priority:earliest:u<unit>/<backlog>`) and the nodes issued; stall runs folded (`C2_SCR` for --tu; test re/tests/test_c2sched.py) |
| `c2origin.py SRC.cpp [--func SUB] [--all] [--col]` / `--tu REAL.cpp --func SUB` | which pass created each temp: per function one line per final temp (`t`num, kind, creating call site, pass name, outer return addresses, CAND when the colourer took it); `--all` also other kinds (kind 15 = the value-numbering pool), `--col` appends the colourer trace, `ORIGIN_ALL=1` keeps recycled records (`C2_SCR` for --tu; test re/tests/test_c2origin.py) |
| `c2symwatch.py SRC.cpp FUNC SYMNUM [OFF]` / `--tu REAL.cpp FUNC SYMNUM [OFF]` | hardware write watch on one field of one symbol record (located through the colourer or RegForTemp in run 1, malloc-relative): who creates, numbers, localizes (+0x14) or frees (+0x28, kind +4 = 0x10) it |
| `c2colvar.py TU.cpp SPEC.py FUNC [SYM..]` | colour order `#sym:prio:reg` of FUNC for each textual variant of a real TU (CRLF-safe; `SHOW=name` prints the full trace) |
| `c2il.py SRC.cpp` / `--tu REAL.cpp --func SUB` | the lowered IL of every function at the rewrite pass (`B<block> op dst <- src`, `vN=reg` colored variables, `tN` temps, `*` last use) with the decisions interleaved |
| `ilpatch.py --tu REAL.cpp ADDR [--stop S] [EDIT..]` / `ilsearch.py` | the IL oracle (il-oracle.md): edit one function's IL at a pass-driver stop or force one decision (`cur:`/`adv:` RegForTemp cursor, `col:` colourer register), let c2 finish, score against sh3.exe; ilsearch ranks single/paired edits |
| `c2var.py` / `c2ilvar.py BASE SPEC [FUNC]` | textual variants (var.py SPEC format) -> asm scratch signature + decisions (+ IL lines) |
| `c2rows.py --tu REAL.cpp --func SUB [--text VARIANT.cpp] [--edge A:B]` | the frame packer's interference rows (table `[0x108a7894]`, index sym+0x3c, sparse bit sets of symbol indices tested by 0x1077b3c9 from 0x10790d6a) per candidate by name, and a replay of the second pass's first-fit (groups scanned from the newest back; parameters have no groups there) that reproduces c2frame's groups; `--edge` adds an interference before the replay. A function-level address-taken local interferes with every later symbol, a block- or inline-scoped one only with what is live in its scope (codegen-recipes item 167) |
| `c2mark.py REAL.cpp FUNCSUB [--text VARIANT.cpp] [--sets]` | the colourer's markers: `SAT` saturated instructions (limit, coloured globals, temps) and `MARK` lines (instruction, producer, set size) in order with POP / PICK; see "Markers"; `FENCE` (fableX1): the fence pass's node and register sets, its block groups with the registers each group uses, the predicted fences and a check against the markers really made (`predict()` / `read_blocks()` importable) |
| `c2short.py REAL.cpp FUNCSUB [--text VARIANT.cpp]` | c2col's trace plus the short-web filter 0x10782978 (fableX2): `SHORT` lines (references, benefit, priority, defining opcode of every node that passes it) and the outcome (`to memory`, `fold attempt`); see "Benefit bookkeeping" |
| `c2fuse.py REAL.cpp FUNCSUB [--text VARIANT.cpp]` | the /G6 load-op pairs: `FORWARD` (a split load kept because its memory is read again) and `FUSE` lines (each flagged tuple the fuser 0x107b7d09 visits, the tuple in front of it, `fused` / `left split`); see "Load-op splitting" |
| `c2save.py REAL.cpp ADDR [--text VARIANT.cpp] [--il]` | callee-save placement (fableX4): USE per block with predecessors / successors and loop records, NEED per round, the save / restore point lists per round, the calls of 0x107ab5c9, the 0xba / 0xb9 pseudo instructions and the final block list with the new restore blocks; see "Save placement, traced". The matching force is `use:B:REG` in ilpatch.py |
| `c2whatif.py --tu REAL.cpp --func SUB --target "a b|c|.." [--text VARIANT.cpp] [--edges N]` | which change of the packer's input gives sh3.exe's 4-byte groups: every single move of one symbol in the candidate list and every set of up to N added interference edges, replayed with c2rows' first-fit. A hit that moves a symbol into another weight class reads "two of our locals are one variable" (or one is two). Measured with it: the list inside one weight follows the reference that completed the weight (the last one), and a float local initialised with a constant (`mov [x], imm`) is not killed by that store, so it is live around its loops and stands in every row there (codegen-recipes item 169) |
| `c2keys.py TU.cpp ADDR [--spec SPEC.py] [--all]` | the commutative operand sort: every comparator call 0x1076a394 inside one function of a real TU with both operands' keys and the temp numbers behind them (`C2_SCR`) |
| `ilpatch2.py` | ilpatch.py plus the stop `pre` (0x1075fa6e, before the address-mode pass) and the edits `opswap:I:K` / `memswap:I:K` (operand order, base/index) |
| `xjtrace.py REAL.cpp VARIANT.cpp\|- FUNCSUB` | the late cross-jump 0x107b6ddd per `jmp L` (fableS17): the jump, region A (in front of the jump), region B (in front of L), every matched pair, the result; see "The late cross-jump, located" |
| `ilwatch.py REAL.cpp VARIANT.cpp\|- FUNCSUB STOP IDX:OFF ..` | hardware write watches on fields of IL instruction nodes (index as `ilpatch.py --dump` prints it at STOP) from the stop to the end of the compile: eip, new value, backtrace (which pass unlinks / moves / retargets an instruction) |
| `ilmem.py REAL.cpp VARIANT.cpp\|- FUNCSUB STOP` | per instruction the fields the cross-jump's equality test compares (byte +9, word +0xa; per memory operand +0x2c, displacement, the two flag nibbles) |
| `looptrace.py SRC.cpp FUNCSUB` / `--tu REAL.cpp VARIANT.cpp\|- FUNCSUB` | the unroll walk per loop (fableS18): class, statistics (blocks, stores, loads, N, trip count), unroll factor, the walk's result (1 = the function's IL is rebuilt) |
| `rebuilt.py SRC.cpp FUNCSUB` / `--tu REAL.cpp VARIANT.cpp\|- FUNCSUB` | the lines whose IL the unroll walk rebuilds from trees (0x1073beef); nothing for a function without a candidate loop |
| `nounroll.py --tu REAL.cpp ADDR [ilpatch options]` | ilpatch.py's score with the walk forced off (every loop class 15: no unroll, no rebuild), `NU_KEEP=1` plain, `NU_KEEP=1 NU_REBUILD=1` the rebuild forced on; `NU_FUNC` limits the force to one function |
| `t3_watch.py SRC IDX [OFF]` | hardware-watch who writes field OFF of the IDX-th /FA-printed operand (two runs, malloc-relative) |
| `t1_regprint.py`, `t2_opnds.py`, `t4_regmap.py`, `t6_fname.py`, `t7_raw.py` | the probes used to find the above (register prints, operand nodes, REGS writes, function name, raw node dumps) |
| `pe.py`, `strs.py`, `opttab.py`, `icelines.py`, `imports.py`, `callers.py` | static helpers on c2.dll (sections/xrefs/disassembly, strings, option table, ICE line sites, imports, call sites) |

Cost: about 2 s for a small repro and 25 s for PageBarracks.cpp (`--func UpdateCrew`, 1800 decisions) under the
debugger. The hook addresses are specific to this c2.dll build. Do not start more than one traced cl per TMP (cltmp
handles TMP).

## Case: CGame::Activate 0x409330 (Game.cpp, DIFF, 6 instructions)

**Resolved 2026-11-15 (fableA2): MATCH.** None of the four mechanisms below: the three hWnd loads are ordinary rotation
picks, taken in statement order StartTimer (ecx, edx) before KillTimer (eax); the layout puts StartTimer last because the
source tests `active` in three consecutive statements and c2 threads the second test (codegen-recipes item 150). The
decisions listed here are those of the one-block form.

Decisions, identical in the real TU and in the 30-line repro `rep/act.cpp`:
```
t184 (vtable load  mov eax,[ecx], B4)          cursor eax->ecx  => eax rot
t183 (KillTimer hWnd load, B6, after push v172) cursor ecx->edx  => ecx rot   busy: esi only (eax free)
t182 (SetTimer(m_66c) hWnd)                     cursor edx->eax  => edx rot
t180 (SetTimer(1) hWnd)                         cursor eax->ecx  => eax rot
```
sh3.exe has eax, ecx, edx for the three hWnd loads. With eax free at t183, that is exactly the result of the cursor
standing at eax there (repro `nosound`: no vtable temp, and the hWnd load lands after `push eax` in eax, as in sh3.exe).
So the original has **no round-robin temp before the KillTimer hWnd load**, or that load is not a round-robin temp.
This leaves four mechanisms that give byte-identical instructions:
1. the vtable load is an IL variable (coloured globally) rather than a lowering temp,
2. the KillTimer hWnd load is an IL variable (coloured eax, first free after `push eax`), and the cursor stays at ecx for t182/t180,
3. ecx and edx are both busy or interfering at t183 (the scan wraps to eax),
4. a cursor reset between the two (only /ZI's 0x2d3: ruled out).

Measured with the tracer (repro, all keep t184 rot / t183 ecx). An inline StopTimer, an inline Snd(int), id, h and s
locals (inside and outside the if), a static Kill(HWND, UINT_PTR) wrapper, a friend Kill(CGame*), a GetHWnd() accessor,
an HWND& accessor, a cast, `this->`, `int Message`, `BOOL ok =`, `if (KillTimer(..))`, the id copied before the store,
comma forms, `!= 0`/`!= NULL`, an early return, goto, an empty-then form and the else form. A volatile m_hWnd renumbers
the temps without changing a register. Layout changes (`if (!active)` first, the sound call after KillTimer) move the
rotation as the tool predicts but change the code. Flags /Zi /Zd /Z7 /GS /Gy /G6 /Oy- /GX /EHsc change nothing. **No
source form found; nothing to apply.** Next step if pursued: map the global colourer (0x1077c08e). Of the four, it
decides mechanisms 1 and 2: which IL values become variables, and when a single-use load or a vtable load stays an IL
value.

## Feasibility (for the remaining DIFFs)

* **Readable:** the local scratch-register key (cursor, busy, interference, preference) exactly. The lowered IL with
  block order, temp vs variable classification and last uses. The writer of any IL field (hardware watch). For an item-96
  DIFF the tool turns "one temp more upstream" into a named temp and instruction in a few seconds, and it checks a
  candidate source form without diffing the asm by hand.
* **Readable since the colourer pass:** the callee-saved choices (items 87/88) as exact priorities and costs (c2col.py).
* **Readable since parB6:** the scheduler (item 97: priorities, ties, unit backlog; c2sched.py) and the order of split
  reloads at an edge (ascending colourer-node index).
* **Not readable yet:** the unit busy table's values per opcode (the region pass, its markers and the fence groups are read since fableX1). Frame-slot packing and the x87 allocator are mapped (parB3). Each is a separate mapping job of the same kind: locate the pass through a watched operand field
  (`t3_watch.py`, as done here for 0x10785f15 / 0x1077fae3), then decompile the choice function. Expect about the effort
  of this probe for each.
* **Source forms:** the key explains why a form works (temp kind and order). It does not produce one. Activate shows
  that the hypothesis space shrinks to a few IL-level mechanisms, but the source construct that yields them can still
  be unknown. The key is not a heap-order key for this decision: temp numbers and heap addresses do not enter, only
  layout order, preferences and liveness.
