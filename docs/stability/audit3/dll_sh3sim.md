# Audit 3: SH3Sim.act, reconstruction against the original binary

Read-only audit of the 267 DIFF functions of SH3Sim.act (the functions whose compiled bytes differ from
`vanilla/steam/SH3Sim.act`). Question per function: codegen-only, or a behaviour difference from the original
(a reconstruction bug). Subject is the source as of tag `v1.3` without the `*_CP` hooks and without stage-2
(`STAB_*`) code; line numbers below are `v1.3` line numbers.

## Result

* 267 of 267 DIFF functions have a verdict: 123 read side by side (original disassembly, our disassembly,
  source), 144 by automated comparison only (see Method).
* **1 behaviour difference** (A3-SIM-01, multiplayer only). It is still in the working tree
  (`SubTorpedoSys.cpp:1034, 1039, 1055`).
* 6 functions are precision-only: an x87 intermediate is rounded to float on one side only, or a sum /
  product is associated in another order. Listed under "Precision-only".
* No difference found in single-player simulation logic (torpedoes, sensors, damage, AI, physics, weapons).

## Method

1. Our side: `build\eos_final\sh3sim\SH3Sim.act` (2026-11-25, the last build without the CP hooks) with its
   map. It predates the `cmdr_AIShip::vf38` fix (e008fd3, part of v1.3), so vf38 was compared with that one
   known call excluded.
2. Automated triage of all 267 (capstone; scripts in the scratch directory, not in the repo): per function, on
   both sides, the multiset of float / integer constants, call targets by name, import calls, vtable-slot calls,
   memory accesses by displacement, width and direction (read / write), x87 operations, compare classes
   (signed / unsigned / parity), setcc, sign and zero extensions; callees expanded to depth 0, 1, 2 and 4 to
   cancel inlining differences. 144 functions have no difference in any feature; of those, 15 have an identical
   register-abstracted instruction sequence, 31 the same instructions in another order, 98 differ in a few
   instructions (commuted `fmul` / `fadd` operands, spills, branch layout; the differing instructions were
   listed and scanned, two non-commutative cases, `CSimUnitBase::ToTarget` and `unit_Submarine::vf42`, were
   traced by hand and are the same expressions).
3. The other 123 functions were read side by side by seven reviewers working in parallel, each store, call,
   compare, branch and x87 operation matched; several were additionally run in an emulator on both sides
   (class constructors, the Cannon / KGun serialisers, seven message `Serialize` functions: whole memory equal
   afterwards).
4. Cross-checks outside the DIFF list: 223 vtables / 3499 slots of our image against the original's (equal up
   to adjustor thunks; 20 vtables without a known original address not compared); 37 named initialised data
   objects (equal).

What the automated class does not prove: a wrong operand order or branch polarity that leaves every multiset
equal. For those functions the earlier emulation evidence (P8 / P9 / P10: memory reads, call arguments and x87
values compared) is the complement. That evidence did not compare the values *stored* into objects, which is
how A3-SIM-01 survived; the triage here does compare stores (offset, width) and conversions (setcc, movsx /
movzx), and the only setcc / extension differences in the whole image are the ones of A3-SIM-01 and two
harmless ones (`SimAIShipAttack`: `sete; test` vs `cmp; je`; `CSimSubTorpedoNet::OnNetMessage`:
`movzx eax, ax` before a `sub` chain vs `cmp ax, imm`).

## Findings

### A3-SIM-01: the tube messages carry a bool instead of the tube index

* Function: `CSimSubTorpedoNet::SendNetMessage`, 0x1002b770.
* File: `src/silenthunter_root/silenthunter3/src/SH3Sim/SubTorpedoSys.cpp:1034`, `:1039`, `:1055` (same lines
  in the working tree); the field type in `SimMessages.h:253` / `:260` (`bool m_b38`).
* Original: the second argument's low byte is stored as it is, in all three messages.

  ```
  ; 0x978 sOpenTubeMsg                      ; 0x979 sFireTubeMsg                 ; 0x97A sEndFireTubeMsg
  1002b8a4  mov al, byte ptr [esp+0x10]     1002b7fd  mov al, byte ptr [esp+0x10]  1002b7c2  mov al, byte ptr [esp+0x10]
  1002b8a8  mov byte ptr [esi+0x38], al     1002b801  movsx edx, al                1002b7c6  mov byte ptr [esi+0x38], al
                                            1002b804  mov byte ptr [esi+0x38], al
  ```

* Ours: the byte is converted to bool first.

  ```cpp
  o->m_b38 = (bool)(char)p1;      // :1034
  f->m_b38 = (bool)(char)p1;      // :1039
  e->m_b38 = (bool)(char)p1;      // :1055
  ```
  ```
  1001564d  mov dl, byte ptr [esp+0x10]     10015695  mov al, byte ptr [esp+0x10]  10015748  mov cl, byte ptr [esp+0x10]
  10015651  test dl, dl                     10015699  test al, al                  1001574c  test cl, cl
  10015653  setne cl                        1001569e  setne cl                     1001574e  setne cl
  10015656  mov byte ptr [eax+0x38], cl     100156a4  mov byte ptr [esi+0x38], cl  10015751  mov byte ptr [eax+0x38], cl
  ```

* Why it matters: `p1` is the tube index. The callers are `m_pNet->Message(0x978, i, open)` (`:577`),
  `Message(0x979, i, 0)` (`:936`) and `Message(0x97A, i, 0)` (`:955`). The messages serialise +0x38 as a full
  byte (`SimSerByte`, `SimMessages.cpp:266, 275, 286`) and the receiver indexes the tubes with it
  (`OnNetMessage`, `:1075`, `:1085`, `:1101`: `w->m_pTubes[(signed char)msg->m_b38]`).
* Gameplay effect: multiplayer only, on the machines that mirror another player's boat. For tube index 0 and
  1 nothing changes. For tubes 3 to 6 (index 2 to 5) the door, launch and end-of-launch messages all arrive as
  index 1: the mirror opens tube 2's door, launches tube 2's torpedo (with the firing boat's gyro / depth /
  speed settings of the real tube) and detaches tube 2's torpedo, while the tube that really fired stays
  loaded on the mirror. Wrong torpedo origin and tube states on the other players' screens. The sender's own
  simulation is not affected (the sender takes the torpedo from `m_pTubes[(char)p1]`, the raw index, on both
  sides). Single player is not affected.
* Why earlier evidence passed: P9's 576 emulation cases compared memory reads and call arguments, not the
  bytes stored into the new message; coverage was 6 of 6 branches.
* Fix direction (not applied, the audit is read-only): store the raw byte, as `KGun.cpp:309` already does
  (`*(char *)&m->m_b38 = (char)p1;`).
* Confidence: high (both disassemblies and the source agree; the rest of the function was matched field by
  field).

## Precision-only (not behaviour bugs)

The same expressions with the same operands, constants and compares; one side rounds an intermediate through a
float store, or associates a sum / product differently. Last-bit effects at most, none where a float store
round-trips on both sides; with the x87 at 24-bit precision the rounding-step cases vanish entirely. The x87
control word the game runs these with was not determined in this audit.

| function | address | v1.3 file:line | what differs |
|---|---|---|---|
| `amun_Torpedo::Update` | 0x10021fc0 | Torpedo.cpp:490-491, 544-547 | step vector `a[0]` not rounded to float in ours (original `10022345 fstp dword [esp+0x18]`); rows 1 and 2 of the position transform and the bounce dot products summed in another order; `k` summed in another order. Feeds the dud threshold `k > 0.0515` only at the last bit |
| `cmdr_AIFight::Detect` | 0x10016d40 | AIFight.cpp:465 | line-of-sight height at a blocking hull: `(A*inv)*x` in the original (`10017782 fmul [esp+0x2c]; fmul [esp+0x74]`), `(A*x)*inv` in ours |
| `unit_Airplane::vf35` | 0x10003990 | Airplane.cpp:277-317 | `h2` rounded to float and reloaded in the original (`10003a18 fst dword [esp+0x1c]` ... `10003c46 fld`), kept on the x87 stack in ours; `d[1]` the other way round |
| `amun_AcousticTorpedo::vf29` | 0x100236b0 | AcousticTorpedo.cpp:92-95 | `d[1]` rounded in the original (`100237a7 fstp dword [esp+0x20]`), not in ours (already noted in the source comment) |
| `obj_Pendulum::Update` | 0x1002f2f0 | Extensible.cpp:462-464 | `kk*c[1]`, `kk*c[2]` stored before the add in the original (`1002f552`, `1002f55c fstp dword`), added unrounded in ours |
| `cmdr_AIShip::Init` | 0x10019740 | AIShip.cpp (waypoint loop) | ours rounds `dx` and `k` to float before `l2` and `k*dx`; the original keeps `dx` in the x87 and rounds `k*dx` |
| `wpn_Cannon::Update` | 0x1000df30 | Cannon.cpp (the `m_n1AC <= 0` test after the reload timer) | original compares the unrounded difference (`fst [esi+0x1ac]; fcomp 0`), ours the stored float; cannot change the result (listed for completeness, counted codegen-only) |

## Notes for the tooling

* The progress report pairs original 0x10025a70 with our `_$E13` (the dynamic initialiser of
  `sAirplaneCmdMsg::s_creator`). The original function at that address is the `sAirplaneCmdMsg` constructor
  (reached by a `jmp` from `CreateObject` 0x10026623); ours inlines that constructor into `CreateObject`. The
  fields initialised are the same; only the pairing is wrong.
* Our `SimWriteInt` and `SimPutIntV` are folded to one function; the original has two (0x100255b0, 0x100245e0)
  with the same semantics.
* `Airplane.cpp:314`'s comment "h2 stays in the x87" describes our code, not the original (see the table above).

## Every DIFF function and its verdict

"read side by side" = original and our disassembly walked together with the source. "automated" = no manual
reading; the basis column says which automated comparison holds.

| TU | address | function | verdict | basis |
|---|---|---|---|---|
| AIAirplane | 0x10015900 | `cmdr_AIAirplaneClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.964 (commuted operands, spills, branch layout) |
| AIAirplane | 0x10015a00 | `cmdr_AIAirplane::vf37` | codegen-only | read side by side: ebx popped early, level flag in cl instead of bl (SimMax leaves ecx), m_nF8 reused from edi; `v/tol*2*dt` evaluated as (v/tol*dt)*2 (exact scaling, bit-identical). |
| AIFight | 0x10016950 | `CAIPoint ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.950) |
| AIFight | 0x10016d40 | `cmdr_AIFight::Detect` | precision-only | read side by side: identical logic/stores/calls; one product chain `*inv*x` vs `*x*inv` (P2); frame 0x58 vs 0x4c, me reloaded from the stack instead of ebp, [edi-0x18] vs [edi+0x8c] addressing |
| AIFight | 0x10018170 | `cmdr_AIFight::vf33` | codegen-only | read side by side: only stack offsets (+4), register choice; `fmul dword 0.0523598753f` vs `fmul qword` of the same float value widened (0x3FAACEE9E0000000 == 0x3D56774F exactly) |
| AIFight | 0x10018af0 | `cmdr_AIFight::Engage` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.976 (commuted operands, spills, branch layout) |
| AIHumanSub | 0x10018ea0 | `cmdr_AIHumanSub::Init` | codegen-only | read side by side: the two pointer stores (sub+0x370 / sub+0x300) emitted in the other order, no dependency |
| AIShip | 0x10019130 | `CAIShipGroup::Merge` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.895 (commuted operands, spills, branch layout) |
| AIShip | 0x100193b0 | `cmdr_AIShip ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.930) |
| AIShip | 0x100194e0 | `cmdr_AIShip::cmdr_AIShip(cmdr_AIShip&)` | codegen-only | read side by side: `cmp word [game+0x82c],0x795; ja` vs `cmp ..,0x796; jae` (same test); store order only |
| AIShip | 0x10019740 | `cmdr_AIShip::Init` | precision-only | read side by side: waypoint loop: ours rounds dx and k to float before l2 / k*dx, original keeps dx in the register and rounds k*dx; original carries a dead `0*k` x87 value; same stores, calls, order |
| AIShip | 0x100199d0 | `cmdr_AIShip::Update` | codegen-only | read side by side: m_f180 copied with fld/fstp vs mov; vtable slots, args, timer compare identical |
| AIShip | 0x10019df0 | `cmdr_AIShip::LeaveFormation` | codegen-only | read side by side: register allocation (Link through register vs memory), Promote/Disband argument loads merged; unrolled loop bodies identical |
| AIShip | 0x1001a220 | `cmdr_AIShip::NewPoint` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.954 (commuted operands, spills, branch layout) |
| AIShip | 0x1001a2b0 | `cmdr_AIShip::vf35` | codegen-only | read side by side: priority table index `kind*0x1c+tbl+[n1C*4]` vs `(kind*7+n1C)*4+tbl`; compares with swapped operands and matching jcc |
| AIShip | 0x1001a490 | `cmdr_AIShip::vf30` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.972 (commuted operands, spills, branch layout) |
| AIShip | 0x1001a830 | `cmdr_AIShip::vf36` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.981 (commuted operands, spills, branch layout) |
| AIShip | 0x1001aa60 | `SimAIShipNearest` | codegen-only | read side by side: LTCG convention differs (list in eax + `ret 4` vs edx + caller cleanup; callers consistent); pointer-based vs direct displacement |
| AIShip | 0x1001aae0 | `cmdr_AIShip::vf32` | codegen-only | read side by side: frame (ebp-aligned), register choice, ToScene/Nearest register conventions (verified against callee), role-4 dot product summed in another order with a `*0.0f` term (same value); all orders' fields, constants, vtables, list links identical |
| AIShip | 0x1001bc50 | `SimAIShipBox` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.746 (commuted operands, spills, branch layout) |
| AIShip | 0x1001bd40 | `SimAIShipCenter` | codegen-only | read side by side: `add eax,0xb0; [eax+4]` vs `[eax+0xb4]` |
| AIShip | 0x1001be30 | `SimAIShipDir` | codegen-only | read side by side: same |
| AIShip | 0x1001bea0 | `SimAIShipStation` | codegen-only | read side by side: throttle: speed reloaded vs kept on the x87 stack |
| AIShip | 0x1001bfa0 | `SimAIShipAttack` | codegen-only | read side by side: stack slot assignment, `sete/test` vs `cmp/je`, v<6.18 and \|r\|>\|state\| compares with swapped operands + matching masks; Fire/Launch/Message arguments identical (K-gun 4th arg = lat on both sides) |
| AIShip | 0x1001c6b0 | `SimAIShipKeep` | codegen-only | read side by side: commutative add order, `mov [ebx],-1.0f` vs fld/fstp, tail layout |
| AIShip | 0x1001c930 | `SimAIShipFollow` | codegen-only | read side by side: block order, m_f180 via fld/fst, `r*-1/r*1` tails merged, dot product terms in another order (d[1] = 0) |
| AIShip | 0x1001cab0 | `cmdr_AIShip::vf37` | codegen-only | read side by side: block order (no-order path first), SimClamp(+-1 / +-0.5) inlined in ours vs called in the original; jump table targets map 1:1; all call arguments identical |
| AIShip | 0x1001d110 | `cmdr_AIShip::vf38` | codegen-only | read side by side: rec0 kept as float and tested in the loop vs a bool precomputed (same value); `d<=bestD`, `t<=bestT`, depth test with swapped operands + matching masks; probe struct fields identical; (known slot-17 argument excluded) |
| AIShip | 0x1001da20 | `cmdr_AIShip::vf39` | codegen-only | read side by side: register allocation, m_nF8 cached in another register; flood weight w tested against 0.8 on both sides |
| AIUnit | 0x1001df00 | `cmdr_AIUnit copy ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.981) |
| AIUnit | 0x1001e040 | `cmdr_AIUnit::Init` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.988) |
| AIUnit | 0x1001e250 | `cmdr_AIUnit::Message` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.685 (commuted operands, spills, branch layout) |
| AIUnit | 0x1001e310 | `SimAIHostile` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.852 (commuted operands, spills, branch layout) |
| AIUnit | 0x1001e410 | `cmdr_AIUnit::LeaveFormation` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.967 (commuted operands, spills, branch layout) |
| AIUnit | 0x1001e5a0 | `cmdr_AIUnit::Update` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| AcousticTorpedo | 0x10023580 | `amun_AcousticTorpedoClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.969 (commuted operands, spills, branch layout) |
| AcousticTorpedo | 0x10023630 | `amun_AcousticTorpedo::Init` | codegen-only | read side by side: fcomp/reload vs fcom/fstp for the two SimMax; store of m_f130 moved; same values (NaN path too) |
| AcousticTorpedo | 0x100236b0 | `amun_AcousticTorpedo::vf29` | precision-only | read side by side: same operands, compares (mask 5 / 0x41), offsets, stores; only d[1] rounding step differs |
| Airplane | 0x10002e30 | `CSimHydroNet deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.962 (commuted operands, spills, branch layout) |
| Airplane | 0x10002ea0 | `CSimAirplaneNet ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.967) |
| Airplane | 0x10002f70 | `CSimAirplaneNet deleting dtor` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Airplane | 0x10002f90 | `CSimAirplaneNet dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.947 (commuted operands, spills, branch layout) |
| Airplane | 0x10003170 | `unit_Airplane::Clone` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.914 (commuted operands, spills, branch layout) |
| Airplane | 0x100031e0 | `unit_AirplaneClass::unit_AirplaneClass` | codegen-only | read side by side: register renaming (ebx/ebp/edi); same strings, offsets, vtables (map 1:1), same nesting |
| Airplane | 0x10003420 | `unit_Airplane ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.875) |
| Airplane | 0x100034b0 | `unit_Airplane copy ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.939 (commuted operands, spills, branch layout) |
| Airplane | 0x10003600 | `unit_Airplane::Init` | codegen-only | read side by side: commutative fmul/fadd operand order; load of [esi+0x2d4] moved (no intervening store); loop alignment |
| Airplane | 0x10003990 | `unit_Airplane::vf35` | precision-only | read side by side: h2 and d[1] float-rounded at different points (see note); all compares, masks, constants, stores, vcalls (0xa4, 0xc x4) and arguments equal |
| Airplane | 0x100040a0 | `unit_Airplane::vf40` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.990) |
| Bold | 0x1001e8a0 | `CSimAmmo::Hit` | codegen-only | read side by side: reload vs reuse of [edx+4]; same call (slot 0xc, args 0x2DD7AA03, this, 0) |
| Bold | 0x1001e940 | `amun_Bold::Clone` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.951 (commuted operands, spills, branch layout) |
| Bold | 0x1001e9e0 | `amun_BoldClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.971 (commuted operands, spills, branch layout) |
| Bold | 0x1001eb20 | `amun_Bold ctor` | codegen-only | read side by side: same stores, other order; +0x1a8 gets 0.05 on both |
| BoldsLauncher | 0x1000bbf0 | `wpn_BoldsLauncherClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.976 (commuted operands, spills, branch layout) |
| BoldsLauncher | 0x1000bdc0 | `wpn_BoldsLauncher::Fire` | codegen-only | read side by side: frame 0x1c vs 0x18; [ebx+0xb4] kept on x87 instead of a stack temp; same stores to +0xc0/+0xc4/+0xc8, [+0x130]+0x4c/+0x5c |
| BoldsLauncher | 0x1000c010 | `wpn_BoldsLauncher::Init` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.909 (commuted operands, spills, branch layout) |
| BoldsLauncher | 0x1002cd10 | `CSimBoldsNet::SerializeState` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.792 (commuted operands, spills, branch layout) |
| Bomb | 0x1001ee80 | `CSimBombNet deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.952 (commuted operands, spills, branch layout) |
| Bomb | 0x1001f110 | `amun_Bomb::Init` | codegen-only | read side by side: original inlines SimFindCtl(o, AIRPLANE, false) (lists +0xa0, +0x24), ours calls it; rest identical |
| Cannon | 0x1000c190 | `CSimTurretNet deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.957 (commuted operands, spills, branch layout) |
| Cannon | 0x1000c2c0 | `CSimCannonNet deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.960 (commuted operands, spills, branch layout) |
| Cannon | 0x1000c440 | `wpn_CannonClass ctor` | codegen-only | read side by side: EngAlloc order only; property tree identical (emulated) |
| Cannon | 0x1000cc90 | `wpn_Cannon ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.910) |
| Cannon | 0x1000ce40 | `wpn_Cannon copy ctor` | codegen-only | read side by side: +0x190 stored once vs early; same values |
| Cannon | 0x1000d100 | `wpn_Cannon::Init` | codegen-only | read side by side: pointer indexing, x87 stack shuffling in the bisection; same expression |
| Cannon | 0x1000d6c0 | `wpn_Cannon::vf33` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.967 (commuted operands, spills, branch layout) |
| Cannon | 0x1000db40 | `wpn_Cannon::vf28` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.969 (commuted operands, spills, branch layout) |
| Cannon | 0x1000dd10 | `wpn_Cannon::Shoot` | codegen-only | read side by side: block order, register choice |
| Cannon | 0x1000df30 | `wpn_Cannon::Update` | codegen-only | read side by side: register swap ebx/ebp, 2 kept in bl, commutative operand order, fst/fcomp vs fstp/fld/fcomp tail |
| Cannon | 0x10029e40 | `CSimCannonNet::SendNetMessage` | codegen-only | read side by side: raw byte store both; base cast null check; tail jmp vs call |
| Cannon | 0x10029f00 | `CSimCannonNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.974) |
| Cannon | 0x10029fe0 | `CSimCannonNet::SerializeState` | codegen-only | read side by side: SimSerInt inlined in the original; same fields/order/conditions (emulated) |
| DCRack | 0x1000ea10 | `wpn_DCRackClass::wpn_DCRackClass` | codegen-only | read side by side: identical instruction stream; the one "different" vtable is CListProp's on both sides (entries compared) |
| DCRack | 0x1000eb90 | `wpn_DCRack ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.972) |
| DCRack | 0x1000ec60 | `wpn_DCRack::wpn_DCRack(wpn_DCRack&)` | codegen-only | read side by side: store of +0xb8 / +0xbc moved, source pointer reloaded instead of spilled; same copies and zeroing |
| DCRack | 0x1000ee20 | `wpn_DCRack::Init` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.962 (commuted operands, spills, branch layout) |
| DCRack | 0x1000f1d0 | `wpn_DCRack::Update` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| DCRack | 0x1002a8b0 | `CSimDCRackNet deleting dtor` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| DCRack | 0x1002a8f0 | `CSimDCRackNet dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.938 (commuted operands, spills, branch layout) |
| DCRack | 0x1002ab20 | `CSimDCRackNet::SerializeState` | codegen-only | read side by side: recs[i]+4 (stride 8, signed jl), +0xbc, +0xdc, +0xe0 as BE dwords, same room/error tests; only `mov [..],dh` vs shr 8 and stack re-reads |
| DepthCharge | 0x1001f340 | `amun_DepthChargeClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.980 (commuted operands, spills, branch layout) |
| DepthCharge | 0x1001f650 | `amun_DepthCharge ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.769) |
| DepthCharge | 0x1001f970 | `amun_DepthCharge::Update` | codegen-only | read side by side: registers (obj ebx->esi, pos ebp->ebx); drag terms computed per component instead of all-loaded-first (same values, reads before stores); m_vVel[1] kept in a float temp before the fall-speed subtraction (same float rounding); `f[0x74]*=0.5` after `f[0x74]=0` elided (0*0.5=0); tail duplicated; known p-null test not reported. Trace/Explode args, vtable slots 0x14/0x38/0x40/0x54, all compare masks and constants equal. |
| DepthCharge | 0x10020080 | `amun_DepthCharge::Hit` | codegen-only | read side by side: instruction order only (m_fRange read before instead of after Normalize; random float goes through a stack temp before push); args to vf+0x74 / vf+0x7c, clamp masks, constants 10 / -1.5 / -1 / 0.2+0.3 / 0.2+0.6 equal. |
| Extensible | 0x1002e730 | `obj_ExtensibleClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.962 (commuted operands, spills, branch layout) |
| Extensible | 0x1002e960 | `obj_Extensible::Init` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.941 (commuted operands, spills, branch layout) |
| Extensible | 0x1002eb10 | `obj_Extensible::GetHeight` | codegen-only | read side by side: (c8-c4)*b8 (+c4) with a merged tail |
| Extensible | 0x1002eb50 | `obj_Extensible::SetHeight` | codegen-only | read side by side: abs path identical; relative path tail-duplicated, same clamp compares incl. NaN |
| Extensible | 0x1002ef10 | `obj_Snorkel::Update` | codegen-only | read side by side: sub pointer spilled to stack; final max(m_fD0, g) is fcomp D0,g/0x41 vs fcom g,D0/5: same result |
| Extensible | 0x1002f1b0 | `obj_Pendulum::Init` | codegen-only | read side by side: [eax+4]/[eax+8] vs [esi+0xb8]/[esi+0xbc]; store order of m_bCC |
| Extensible | 0x1002f2f0 | `obj_Pendulum::Update` | precision-only | read side by side: register/stack layout; all call args, offsets, compares equal; c[1], c[2] rounding step only |
| FaTorpedo | 0x100232b0 | `amun_FaTorpedoClass ctor` | codegen-only | read side by side: instruction-identical; only the address of the "" literal differs (original tail-merges it into another string). |
| FaTorpedo | 0x10023450 | `amun_FaTorpedo copy ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.909 (commuted operands, spills, branch layout) |
| FaTorpedo | 0x100234d0 | `amun_FaTorpedo::Set12C` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.966) |
| Funnel | 0x1002f670 | `obj_FunnelClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.983 (commuted operands, spills, branch layout) |
| Funnel | 0x1002f980 | `obj_Funnel::Init` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.879 (commuted operands, spills, branch layout) |
| Hedgehog | 0x1000f530 | `wpn_HedgehogClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.970 (commuted operands, spills, branch layout) |
| Hedgehog | 0x1000fab0 | `wpn_Hedgehog::vf26` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.962 (commuted operands, spills, branch layout) |
| Hedgehog | 0x1002b5e0 | `CSimHedgehogNet::SerializeState` | codegen-only | read side by side: register convention of the Sim* helpers differs (LTCG); orig calls SimWriteInt 0x100255b0 (stack arg), ours a register-arg clone (our 0x10027990) with identical body; SimPutInt inlined identically; bit loop, RemoveChild(o,0,1)/DeleteMe slots equal |
| Hydro | 0x10004750 | `obj_Hydro::Clone` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.970 (commuted operands, spills, branch layout) |
| Hydro | 0x100047c0 | `obj_HydroClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.952 (commuted operands, spills, branch layout) |
| Hydro | 0x10004dd0 | `obj_Hydro ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.864) |
| Hydro | 0x10004fb0 | `obj_Hydro::obj_Hydro(obj_Hydro&)` | codegen-only | read side by side: m_v2A0/m_v2AC copied through lea'd pointers; src kept in ebx; m_p298 stored before instead of after the memcpy |
| Hydro | 0x100051e0 | `obj_Hydro::Init` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.964) |
| Hydro | 0x10005b00 | `obj_Hydro::vf35` | codegen-only | read side by side: commuted fmul operands; the three drag clamps compare A?B with swapped operands and the matching mask (5/jp vs 0x41/jne, same result incl. NaN and equality); min(h,q[0]) with swapped loads |
| Hydro | 0x100061a0 | `obj_Hydro::vf32` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.994) |
| KGun | 0x10010310 | `wpn_KGunClass ctor` | codegen-only | read side by side: stack slots swapped; property tree identical (emulated) |
| KGun | 0x10010660 | `wpn_KGun copy ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.994 (commuted operands, spills, branch layout) |
| KGun | 0x10010a60 | `wpn_KGun::Update` | codegen-only | read side by side: registers; eax kept across SimMulM3 (callee does not touch it) |
| KGun | 0x1002ae40 | `CSimKGunNet::OnNetMessage` | codegen-only | read side by side: block order, registers; movsx of m_b38 on both |
| KGun | 0x1002b100 | `CSimKGunNet::SerializeState` | codegen-only | read side by side: byte extraction via shr vs stack bytes (emulated) |
| LuTorpedo | 0x10022ec0 | `amun_LuTorpedoClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.969 (commuted operands, spills, branch layout) |
| Searchlight | 0x10010eb0 | `wpn_SearchlightClass ctor` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Searchlight | 0x10011280 | `wpn_Searchlight::Update` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.973 (commuted operands, spills, branch layout) |
| Sensor | 0x1002fab0 | `obj_SensorClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.957 (commuted operands, spills, branch layout) |
| Shell | 0x10020350 | `amun_ShellClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.987 (commuted operands, spills, branch layout) |
| Shell | 0x10020530 | `amun_Shell ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.882) |
| Shell | 0x100206f0 | `amun_Shell::Update` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.982 (commuted operands, spills, branch layout) |
| Ship | 0x10006710 | `CSimShipNet deleting dtor` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Ship | 0x10006730 | `CSimShipNet dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.944 (commuted operands, spills, branch layout) |
| Ship | 0x10006790 | `unit_Ship::Clone` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.944 (commuted operands, spills, branch layout) |
| Ship | 0x10006800 | `unit_ShipClass ctor` | codegen-only | read side by side: esi/edi/ebp swaps; push sequence (strings, offsets, sizes), vtables and link order identical. |
| Ship | 0x10006d00 | `unit_Ship copy ctor` | codegen-only | read side by side: LTCG register convention (this/other) differs consistently; m_pRecs stored before instead of after the memcpy; same copies, counts (0xb, 8 dwords), zeroed fields. |
| Ship | 0x10006f40 | `SAirWing::Attach` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.964) |
| Ship | 0x100070b0 | `SShip300::Init` | codegen-only | read side by side: `fcom/fld st(0)` vs `fcomp/fld [mem]`, `shl eax,2` vs `lea edx,[eax*4]`; same stores. |
| Ship | 0x100071d0 | `unit_Ship::GetWetArea` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.828 (commuted operands, spills, branch layout) |
| Ship | 0x10007450 | `unit_Ship::Init` | codegen-only | read side by side: `this` in ebp instead of a stack slot, ebx used as zero register (re-zeroed at loop end); record pointer in a stack slot; switch byte tables compared: same 9 kinds (05 45 4d 5d 61 65 9d a2 bd); Attach args and all stores equal. |
| Ship | 0x10007a00 | `SAirWing::Act` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.961 (commuted operands, spills, branch layout) |
| Ship | 0x10007d80 | `unit_Ship::vf42` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.991 (commuted operands, spills, branch layout) |
| Ship | 0x100080e0 | `unit_Ship::Message` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.720 (commuted operands, spills, branch layout) |
| Ship | 0x100081a0 | `unit_Ship::vf40` | codegen-only | read side by side: debug text; operand load order / fdivr only, atan2 operand order verified equal. |
| Sim | 0x10001230 | `CSimController::ToScene` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Sim | 0x100012c0 | `CSimController::ToSceneScaled` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Sim | 0x10001350 | `CSimController::Init` | codegen-only | read side by side: World() reused instead of reloaded; `inc [esi+0x18]` vs load/inc/store |
| Sim | 0x100013e0 | `CSimController::Action` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.904 (commuted operands, spills, branch layout) |
| Sim | 0x10001440 | `CSimController::Message` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Sim | 0x10001580 | `CSimLinked::FindController` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.976 (commuted operands, spills, branch layout) |
| Sim | 0x10001730 | `_SimMan deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.957 (commuted operands, spills, branch layout) |
| Sim | 0x100017b0 | `_SimMan::~_SimMan` | codegen-only | read side by side: `this` on stack + ret 4 (orig) vs ecx + tail jmp (ours): LTCG convention; same stores/calls |
| Sim | 0x10001a10 | `_SimMan::Update` | codegen-only | read side by side: wave loops unrolled x4 + remainder (orig) vs simple loop (ours); 4225 elements, same stores (prev, speeds, m_fWaves), same compares |
| Sim | 0x10001db0 | `_SimMan::Message` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.947) |
| Sim | 0x10002ae0 | `SimUpdateMatrices` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.920 (commuted operands, spills, branch layout) |
| Sim | 0x10002c70 | `CSimObjMsg dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.915 (commuted operands, spills, branch layout) |
| SimLabel | 0x1002e460 | `_SimLabelClass ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.969 (commuted operands, spills, branch layout) |
| SimLabel | 0x1002e650 | `CSimAttached::Bind` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.963 (commuted operands, spills, branch layout) |
| SimMessages | 0x10025890 | `sObjPosMsg::Serialize` | codegen-only | read side by side: callee register conventions (emulated) |
| SimMessages | 0x10025940 | `sHydroStatMsg::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.968 (commuted operands, spills, branch layout) |
| SimMessages | 0x10025980 | `sShipCmdMsg::Serialize` | codegen-only | read side by side: loop counter in memory vs ebx; signed char count on both (emulated) |
| SimMessages | 0x10025a70 | `_$E13` (really sAirplaneCmdMsg ctor)` | codegen-only | read side by side: mis-paired symbol; ctor inlined in our CreateObject with identical fields |
| SimMessages | 0x10025af0 | `sAirplaneCmdMsg::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.955 (commuted operands, spills, branch layout) |
| SimMessages | 0x10025b50 | `sSubDepthMsg::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.912 (commuted operands, spills, branch layout) |
| SimMessages | 0x10025bc0 | `sTurretAnglesMsg::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.741 (commuted operands, spills, branch layout) |
| SimMessages | 0x10025c00 | `sCannonFireMsg::Serialize` | codegen-only | read side by side: conventions (emulated) |
| SimMessages | 0x10025cd0 | `sDCRackFireMsg::Serialize` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| SimMessages | 0x10025d10 | `sKGunFireMsg ctor` | codegen-only | read side by side: store order |
| SimMessages | 0x10025d50 | `sKGunFireMsg::Serialize` | codegen-only | read side by side: conventions (emulated) |
| SimMessages | 0x10025ea0 | `sFireTubeMsg::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.949 (commuted operands, spills, branch layout) |
| SimMessages | 0x10025fc0 | `sBombFireMsg ctor` | codegen-only | read side by side: store order |
| SimMessages | 0x10026030 | `sBombFireMsg::Serialize` | codegen-only | read side by side: conventions (emulated) |
| SimMessages | 0x10026160 | `sTorpedoPosMsg::Serialize` | codegen-only | read side by side: conventions (emulated) |
| SimMessages | 0x10026200 | `sTorpedoExplMsg ctor` | codegen-only | read side by side: store order |
| SimMessages | 0x10026250 | `sBombFireMsg deleting dtor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.963) |
| SimMessages | 0x100262b0 | `sTorpedoExplMsg::Serialize` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| SimMessages | 0x10026300 | `sExtensiblePosMsg::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.727 (commuted operands, spills, branch layout) |
| SimMessages | 0x10026390 | `sContactMsg::Serialize` | codegen-only | read side by side: original SimWriteInt/SimReadInt pair = our SimSerInt (emulated) |
| SimMessages | 0x10026610 | `TSimCreator<sAirplaneCmdMsg>::CreateObject` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.267 (commuted operands, spills, branch layout) |
| SimMessages | 0x10026830 | `TSimCreator<sKGunFireMsg>::CreateObject` | codegen-only | read side by side: ctor inlined in the original, called in ours; same fields, size 0x4c |
| SimMessages | 0x10026900 | `TSimCreator<sOpenTubeMsg>::CreateObject` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.435 (commuted operands, spills, branch layout) |
| SimMessages | 0x10026970 | `TSimCreator<sFireTubeMsg>::CreateObject` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.400 (commuted operands, spills, branch layout) |
| SimMessages | 0x100269e0 | `TSimCreator<sEndFireTubeMsg>::CreateObject` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.455 (commuted operands, spills, branch layout) |
| SimNet | 0x100271e0 | `CSimUnitNet::Action` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.941 (commuted operands, spills, branch layout) |
| SimNet | 0x100275d0 | `CSimUnitNet::SerializeState` | codegen-only | read side by side: callee conventions of SimSerPos/SimWriteFloats/SimReadFloats differ; same fields b0, angles, c0, cc, zeroing 110..124 |
| SimNet | 0x10027720 | `CSimHydroNet::Action` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| SimNet | 0x100277a0 | `CSimHydroNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.966) |
| SimNet | 0x10027800 | `CSimHydroNet::SerializeState` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| SimNet | 0x100278c0 | `CSimShipNet::Action` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.953 (commuted operands, spills, branch layout) |
| SimNet | 0x10027a10 | `CSimShipNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.964) |
| SimNet | 0x10027ad0 | `SimSerShipRec` | codegen-only | read side by side: u passed on stack vs ebx; fields 0,8,c,14,18,1c, owner code identical |
| SimNet | 0x10027b80 | `CSimShipNet::SerializeState` | codegen-only | read side by side: same fields 17c, 2f0..2fc, recs, 2b8; value kept in a register instead of re-read from stack |
| SimNet | 0x10027d30 | `CSimAirplaneNet::Action` | codegen-only | read side by side: m_pCtl reloaded for FromScene; dead null test of &m_Cmd dropped |
| SimNet | 0x10027e70 | `CSimAirplaneNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.979) |
| SimNet | 0x10027f30 | `CSimAirplaneNet::SerializeState` | codegen-only | read side by side: same field sequence (17c, 2f0-2fc, recs, 2b8, 3 wings 368/36c/370/374 stride 0x2c, 3d8, 3dc, pos d10,d8,n18); inline FromScene/ToScene identical |
| SimNet | 0x100287e0 | `CSimSubNet::Action` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.950 (commuted operands, spills, branch layout) |
| SimNet | 0x100288d0 | `CSimSubNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.976) |
| SimNet | 0x10028980 | `CSimSubNet::SerializeState` | codegen-only | read side by side: same sequence (348,34c,dbl 360, 390+4i, vcall slot 3 (6, owner!=&m_300, 0), dbl 3a0, 2 planes 3d8.. stride 0x2c, 414,418,424,428,b42c,438,43c,b440, 2x(44c,450,b454) stride 0x14, 480, b4bc, end==pos early out, dbl 358, dbl 398, 31c,310,314,318,38c,380,384,388); frame aligned (ebp) in ours |
| SimNet | 0x10029b40 | `CSimTurretNet::Action` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.941 (commuted operands, spills, branch layout) |
| SimNet | 0x10029bf0 | `CSimTurretNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.968) |
| SimNet | 0x10029c60 | `CSimTurretNet::SerializeState` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.808 (commuted operands, spills, branch layout) |
| SimNet | 0x1002ce60 | `SimSerPos` | codegen-only | read side by side: `scaled` on the stack vs bl; same inline ToScene/ToSceneScaled maths |
| SimNet | 0x1002cf70 | `SimSerPose` | codegen-only | read side by side: callee conventions only |
| SimNet | 0x1002d010 | `SimSerLink` | codegen-only | read side by side: id.machine stored earlier; tail call of SimSerByte |
| SimNet | 0x1002d440 | `SimBlockEnd` | codegen-only | read side by side: n kept in eax instead of re-read from the stack slot |
| SimNet | 0x1002d4f0 | `CSimNetCtl::Serialize` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.972 (commuted operands, spills, branch layout) |
| SimNet | 0x1002d5e0 | `CSimManNet::SerializeState` | codegen-only | read side by side: original calls SimWriteInt (0x100255b0) where ours calls the identical SimPutIntV (folded); deferred cdecl stack cleanup (0x14/0xc/0x20/0x18 verified); same write fields (shell b8,bc,c0x3; DC a8..bc, d4x3, e0x3, bec), same read side incl. launcher search (+0x330 -> +0xb0, +0x334 -> +0xac) and clone sequence |
| SimNetEx | 0x10023950 | `SimNetPost` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.791 (commuted operands, spills, branch layout) |
| SimNetEx | 0x10023990 | `CSimBombNet::SendNetMessage` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.939 (commuted operands, spills, branch layout) |
| SimNetEx | 0x10023aa0 | `CSimBombNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.977) |
| SimNetEx | 0x10023bc0 | `CSimBombNet::SerializeState` | codegen-only | read side by side: same field order (+0x3c byte, +0xf0, pose, +0xa8..+0xbc, floats +0xd4 x3, +0xe0 x3, byte +0xec), same `test ah,1` and Release vcall 0x6c; LTCG calling convention of helpers differs consistently |
| SimNetEx | 0x10023d60 | `CSimTorpedoNet::Action` | codegen-only | read side by side: frame 0x44 vs 0x10 (unused locals, one dead store), fucompp operand order; same stores and Post call |
| SimNetEx | 0x10023fb0 | `CSimTorpedoNet::SendNetMessage` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.950 (commuted operands, spills, branch layout) |
| SimNetEx | 0x10024090 | `CSimTorpedoNet::OnNetMessage` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.958 (commuted operands, spills, branch layout) |
| SimNetEx | 0x10024300 | `CSimTorpedoNet::SerializeState` | codegen-only | read side by side: same 12 SimSerInt fields (+0xbc,+0xc0,+0xec..+0x110) and floats +0x114 x3; argument registers differ |
| SimNetEx | 0x10024450 | `SimSerInt` | codegen-only | read side by side: write: x=*v, error test, pos+4>size (unsigned jbe) -> error=1, bytes x>>24,x>>16,x>>8,x, pos+=4, al=1; read: tail-jmp vs call SimReadInt; al=0 on failure both |
| SimNetEx | 0x100244b0 | `SimWriteFloats` | codegen-only | read side by side: same loop (unsigned n, fld/fstp copy on both sides), BE bytes, `ja` room test, error=1, returns 0/1 |
| SimNetEx | 0x10024510 | `SimReadFloats` | codegen-only | read side by side: same loop, BE byte stores at v[i][0..3], pos+=4, room/error tests, returns; dead stack store only in original |
| SimNetEx | 0x10024580 | `SimReadInt` | codegen-only | read side by side: same tests, BE byte stores, pos+=4, al; dead `mov [esp+4],edx` in original |
| SimNetEx | 0x100245e0 | `SimPutIntV` | codegen-only | read side by side: value on the stack (`ret 4`) vs in edx (LTCG convention, callers consistent); same tests and bytes |
| SimNetEx | 0x10024630 | `SimReadByte` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.900 (commuted operands, spills, branch layout) |
| SimNetEx | 0x10024670 | `SimWriteByte` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.864 (commuted operands, spills, branch layout) |
| SimNetEx | 0x100246d0 | `CSimAIUnitNet::SerializeState` | codegen-only | read side by side: doubles g+0x10, g+8, ints +0x18,+0x78,+0x7c, write/read of +0x34, double ctl+0xc8; original's 0x100255b0 writer and ours' (COMDAT-folded SimPutIntV) are the same BE writer |
| SimNetEx | 0x10024760 | `CSimAIFightNet::SerializeState` | codegen-only | read side by side: write: length placeholder, per point id (default 0xFFFF/0xFF, 2+1 bytes), +0xc..+0x1c, floats +0x64 x4, pos (d10,d8,int), +0x80 x3, +0x8c x3, +0x98..+0xa4, next +4, length patch; read: same order, FindObject vcall 0x54, -0x40 cast, CSimLink::Set called (ours) = inlined (orig), m_n10=0, Remove, Link(+0xe8), `jb` loop |
| SimNetEx | 0x100252b0 | `CSimAIShipNet::SendNetMessage` | codegen-only | read side by side: [eax+0x54] reloaded once more; memcpy/memset registers swapped; same stores |
| SimNetEx | 0x10025400 | `CSimAIShipNet::OnNetMessage` | codegen-only | read side by side: 16-byte copy via base+0x64 pointer vs direct offsets; same stores (+0x14,+0x10,+0xa0,+0x64..+0x70) and calls |
| SimNetEx | 0x100254e0 | `SimSerDouble` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.959) |
| SimNetEx | 0x10025560 | `SimPutDouble` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.696 (commuted operands, spills, branch layout) |
| SimNetEx | 0x10025640 | `CSimExtensibleNet::Action` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.930 (commuted operands, spills, branch layout) |
| SimNetEx | 0x100256d0 | `CSimExtensibleNet::OnNetMessage` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.968) |
| SimNetEx | 0x10025730 | `CSimExtensibleNet::SerializeState` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.867 (commuted operands, spills, branch layout) |
| SimUnit | 0x100305b0 | `CSimUnitBase::GetEnergy` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.368 (commuted operands, spills, branch layout) |
| SimUnit | 0x100306c0 | `CSimUnitBase::GetImpulseFactor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.879) |
| SimUnit | 0x10030780 | `CSimUnitBase::vf27` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.985) |
| SimUnit | 0x10030920 | `CSimUnitBase::ApplyImpulse` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.750 (commuted operands, spills, branch layout) |
| SimUnit | 0x10030a10 | `CSimUnitBase::AddForce` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.875 (commuted operands, spills, branch layout) |
| SimUnit | 0x10030b50 | `CSimUnitBase::Update` | codegen-only | read side by side: m_fMass reloaded from memory instead of kept on the x87 stack (same value, same summation order), temp slots swapped, ebx = edi+0xc vs esi+0x98 (same address) |
| SimUnit | 0x10030f50 | `CSimUnitBase::ToTarget` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.827 (commuted operands, spills, branch layout) |
| SimUnit | 0x10031060 | `CSimUnitBase::MoveTo` | codegen-only | read side by side: commuted adds inside each row (a*b+c*d order), results stored one by one instead of after all three; same values |
| SimUnit | 0x100313f0 | `CSimUnit::GetWetArea` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.857 (commuted operands, spills, branch layout) |
| SimUnit | 0x100314c0 | `CSimUnit::GetLight` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| SubTorpedoSys | 0x10011580 | `wpn_SubTorpedoSysClass ctor` | codegen-only | read side by side: symbolic trace of both sides (w1/sym.py): identical 82-entry log of allocs, ctor calls with all args and chaining, vtable stores |
| SubTorpedoSys | 0x10011d70 | `wpn_SubTorpedoSys copy ctor` | codegen-only | read side by side: `other` kept in edx with reloads vs stack reload; same copies/allocs |
| SubTorpedoSys | 0x100120e0 | `wpn_SubTorpedoSys::Init` | codegen-only | read side by side: ebx/ebp swapped; m_pTubes reloaded per iteration in the limits loop; everything else instruction-equal |
| SubTorpedoSys | 0x10013000 | `wpn_SubTorpedoSys::vf33` | codegen-only | read side by side: base pointer +0x124 vs +0x12c; callee-pop vs caller-pop of SimTdcSolve's stack arg (consistent with its ret) |
| SubTorpedoSys | 0x10013050 | `SimTdcIntercept` | codegen-only | read side by side: one fxch/fmul-mem vs fld/fmul-st/fstp st(1) ordering; same value b'^2 - c/a |
| SubTorpedoSys | 0x10013180 | `SimTdcSolve` | codegen-only | read side by side: link+0x2a0 precomputed; commuted fmul; ret 4 vs ret |
| SubTorpedoSys | 0x10013360 | `wpn_SubTorpedoSys::Reload` | codegen-only | read side by side: ebx/ebp swapped, `xor [mem],1` |
| SubTorpedoSys | 0x10013690 | `wpn_SubTorpedoSys::Launch` | codegen-only | read side by side: edi/ebp swapped, loop offset in stack slot vs ebp |
| SubTorpedoSys | 0x1002b770 | `CSimSubTorpedoNet::SendNetMessage` | **behaviour difference** | read side by side: A3-SIM-01; the rest of the function matches |
| SubTorpedoSys | 0x1002b8f0 | `CSimSubTorpedoNet::OnNetMessage` | codegen-only | read side by side: cmp chain vs sub/dec chain; door block duplicated tail; same stores/calls |
| SubTorpedoSys | 0x1002bae0 | `CSimSubTorpedoNet::SerializeState` | codegen-only | read side by side: see notes |
| Submarine | 0x10008620 | `CSimSubNet deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.929 (commuted operands, spills, branch layout) |
| Submarine | 0x100086a0 | `unit_Submarine::Clone` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.914 (commuted operands, spills, branch layout) |
| Submarine | 0x10008710 | `unit_SubmarineClass::unit_SubmarineClass` | codegen-only | read side by side: the two outer 0x1c allocations kept in swapped registers/slots; same pushes, strings, offsets, vtables (map 1:1) |
| Submarine | 0x10008f80 | `unit_Submarine copy ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.984 (commuted operands, spills, branch layout) |
| Submarine | 0x10009230 | `unit_Submarine::Init` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.952 (commuted operands, spills, branch layout) |
| Submarine | 0x10009b20 | `unit_Submarine::GetWetArea` | codegen-only | read side by side: fx/fy/fz stack slots permuted consistently; clamp with fld st(0) placed differently; same null tests, vcall 0x70(1), constants |
| Submarine | 0x10009f20 | `unit_Submarine::vf42` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.979 (commuted operands, spills, branch layout) |
| Submarine | 0x1000a690 | `SSub41C::Blow` | codegen-only (automated) | automated: register-abstracted instruction sequence identical (register allocation only) |
| Submarine | 0x1000ad20 | `unit_Submarine::vf35` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.974 (commuted operands, spills, branch layout) |
| Submarine | 0x1000b370 | `unit_Submarine::Message` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.920 (commuted operands, spills, branch layout) |
| Submarine | 0x1000b450 | `unit_Submarine::vf40` | codegen-only | read side by side: static s_fT at another .data address; fmul vs sub esp order; asin/ftol resolved by name |
| Torpedo | 0x10020b60 | `CSimTorpedoNet deleting dtor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.958 (commuted operands, spills, branch layout) |
| Torpedo | 0x10021010 | `STorpSteer ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.989) |
| Torpedo | 0x10021180 | `amun_TorpedoClass ctor` | codegen-only | read side by side: zero register vs `xor eax,eax; push eax`, temp slots; all pushed strings/offsets/sizes equal by content (128 pushes compared) |
| Torpedo | 0x100215c0 | `amun_Torpedo ctor` | codegen-only (automated) | automated: the same instructions in another order (register-abstracted multiset identical; ratio 0.889) |
| Torpedo | 0x100216d0 | `amun_Torpedo::amun_Torpedo(amun_Torpedo&)` | codegen-only | read side by side: zero in edi, `shl eax,3` vs lea, block order of the date test; switch jump tables identical case by case; m_f110 store moved after the m_v114 zeroing |
| Torpedo | 0x10021ab0 | `amun_Torpedo::Explode` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.979 (commuted operands, spills, branch layout) |
| Torpedo | 0x10021c70 | `amun_Torpedo::Detonate` | codegen-only | read side by side: hit manager pointer reused instead of reloaded |
| Torpedo | 0x10021fc0 | `amun_Torpedo::Update` | precision-only | read side by side: see P1; all branches, clamps, SimApproach inlines, splash, pistol/dud draws, Trace calls (args/order/vtable slots), bounce, magnetic signal, die/boom tails equal |
| Torpedo | 0x10022d80 | `amun_Torpedo::Hit` | codegen-only | read side by side: pointer reload vs reuse in the two Message calls |
| Turret | 0x10013b80 | `obj_TurretClass ctor` | codegen-only | read side by side: register swaps; push sequence, vtables, link order identical ("angle" in the orig annotation is a mislabel, the bytes are "float" on both sides). |
| Turret | 0x100142c0 | `obj_Turret copy ctor` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.914 (commuted operands, spills, branch layout) |
| Turret | 0x100144b0 | `obj_Turret::Init` | codegen-only | read side by side: register swaps and reordering; final stores [eax+0x38+0x14/0x1c] vs [eax+0x4c/0x54] same addresses; matrix sums commuted only. |
| Turret | 0x10014fa0 | `obj_Turret::TurnYaw` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.811 (commuted operands, spills, branch layout) |
| Turret | 0x10014ff0 | `obj_Turret::TurnPitch` | codegen-only (automated) | automated: identical constants, call targets, field offsets, access widths and directions, compare classes; instruction sequence ratio 0.849 (commuted operands, spills, branch layout) |
| Turret | 0x10015070 | `obj_Turret::vf26` | codegen-only | read side by side: original keeps clamped copies in the arg slots / a local, ours compares against the fields directly; values bit-identical on every path that reaches the later uses. |
| Turret | 0x100151e0 | `obj_Turret::vf27` | codegen-only | read side by side: loop counter/limit in registers instead of stack/reload (m_nRecs not modified in the loop). |
| Turret | 0x100152c0 | `obj_Turret::Update` | codegen-only | read side by side: x/y in stack slots vs registers; same SimClampAngle args, flip logic, SetAngle / SimRotate args. |
