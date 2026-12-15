### SH3Sim.act (P8 / P9 / P10 records): WEAK records, added runs and reviews; P10's partial coverage (audit 5a) (eosB fork E)

Scope: the 267 FUNC-EQ records of SH3Sim (P8 77, P9 / P9b / P9c 83, P10 108 incl. 1 review-only). Coverage from
the packages' evidence re-run on b2 (`build\eosB\sim\SH3Sim.act` + deps): P8 `runcases.py` (1304 runs), P9
`cases9.py` one function per process (`eosB/p9each.sh`; 81 functions, P9's `all` in one process would lose
every edge at a timeout kill), P10 `runcases.py` (2607 runs). Every run of those is as the packages report: P8's 5
failing runs are vf35@unit_Airplane's documented 53-bit exception; P10's 4 FPXO are vf38's documented 53-bit
intermediates; P9's six --fpx-multiset failures (Turret vf26 / vf27, DepthCharge / Torpedo / Cannon Update,
AcousticTorpedo vf29; P9 ran them without --fpx) are triaged by the parent (see the parent's section).

**Before / after (the original's 3123 jccs):** both ways 2107 -> 2211, one way 825 -> 735, never 191 -> 177.
WEAK records 85 -> 77. P10's 108 records: 1278 jccs, 696 / 483 / 99 before, 698 / 481 / 99 after (P10's own
figures 1281 / 698 / 483 / 100 on its build; the 3-jcc difference is cov.py no longer decoding jump tables as
code). **No added run differed; no real difference found.**

Tools (re/archive/experiments/eosB): `e8cases.py` + `e8run.py` (P8's runner with an eosB cases module: ec.py, both
precisions, --fpx with PASS-SPILL), `ut_batch.py` (untaken.py over many records with the logs loaded once),
`fe_sites.py` (untaken verdicts per record / package, the differing blocks listed), `fe_notes.py` (the notes).
Edge logs: `build\eosB\cov\extra_sh3sim_e8*` (the class-constructor runs with the generic recorder: the kbool
recorder P8's runner loads skips functions whose first 24 bytes are equal on both sides, which these are).

**Added runs (0x027f and 0x007f; 0 DIFFERENT anywhere): the Init runs 48, of which 18 PASS and 30 fault alike on
both sides in the found controller's generated object (P8's runner counts a run with no case returning as a
failure; no verdict beyond "same fault"); the class-constructor runs 94 (kbool recorder) + 152 (generic recorder),
all PASS:**

| record | added | jcc both / one / never, before -> after |
|---|---|---|
| unit_Ship::Init 10007450 | P8's init_env world plus controllers in the game's (+0x48) and target's (+0x2c) lists, a child (+0xa0) and a sibling (+0x24) holding controllers; IsKindOf answering 1 (found) or 0 (walked past) | 8/17/31 -> 20/13/23 |
| unit_Submarine::Init 10009230 | the same | 11/16/23 -> 20/13/17 |
| unit_Airplane::Init 10003600 | the same | 7/6/11 -> 8/5/11 |
| the class constructors: unit_SubmarineClass 10008710, obj_HydroClass 100047c0, unit_ShipClass 10006800, obj_SensorClass 1002fab0, unit_AirplaneClass 100031e0, obj_ExtensibleClass 1002e730, obj_FunnelClass 1002f670, cmdr_AIAirplaneClass 10015900, _SimLabelClass 1002e460 | EngAlloc as code failing at its n-th call (fork B's allocn device), n = 1 .. 64, the base-class chain followed; Ship / Submarine / Airplane classes with P8's stack-`this` convention and inherited property tree | 0/23/0 -> 23/0/0; 0/22/0 -> 22/0/0; 7/13/0 -> 19/1/0; 0/11/0 -> 11/0/0; 0/8/0 -> 6/2/0; 0/3/0 -> 3/0/0; 0/2/0 -> 2/0/0; 0/2/0 -> 2/0/0; 0/1/0 -> 1/0/0 |

**Not reached by inputs here: per-site review** (`untaken.py` / `ut_batch.py` over every WEAK record: for each jcc
not taken both ways, the block of the direction the evidence did not run, on both sides, normalised): 1037
untaken blocks, 650 the same normalised code on both sides, 274 differing, 113 unpaired (the aligner could not
pair the jcc: a reordered / inverted branch layout). By package: P8 205 / 32 / 16, P9 77 / 21 / 14, P10 368 / 221
/ 83 (listings: `build\eosB\forkE\ut_after.txt`).

* **P10's never-reached jccs (audit 5a), per site.** 99 never-reached jccs (198 untaken blocks: 113 identical,
  61 differing, 24 unpaired); every differing / unpaired block was read by hand
  (`build\eosB\forkE\p10_never_differs.txt`):
  * zero register vs immediate (`cmp eax, ebx` / `push ebx` with ebx = 0 in the original, `test eax, eax` /
    `push 0` in ours), stack offsets, register choice, a hoisted independent load: vf32's group / order-list
    walks (1001b348..1001ba47: the `+4` next-pointer loops, the EngAlloc(0x14) node allocations, the
    `push 0; call SetTarget` arms), SimAIShipKeep's rudder clamp arms, LeaveFormation's x87 pops, vf37
    (cmdr_AIAirplane)'s epilogue (one more callee-saved register in the original);
  * the same constants at other addresses (constcmp.py: equal values) and the double conversion of the random
    draws (`fild; jge; fadd 2^32; fmul 2^-32`): vf32 1001b633 / 1001b676 / 1001b6bd, vf33 10018a63, vf36
    1001a9f7;
  * CSimManNet::SerializeState 1002daee..1002dbbd (14 unpaired): the reader's owner search, two loops over the
    owner's +0x330 / +0x334 lists, each node's +0xc record searched for the record id (+0xb4 count, +0xb8 array
    of 8-byte entries) and +0xb0 / +0xac taken on a hit: read in full on both sides, the same loops, fields,
    strides and results; ours keeps the search key in ebx and the result in a stack slot, the original the other
    way round (the "Paths reviewed side by side" of P10.md);
  * vf38 1001d395..1001d7ff (13 differing, 2 unpaired): the terrain-probe and collision-avoidance arms; the
    aligner paired neighbouring fcom sites (orig `test ah, 1; jne` with ours `test ah, 0x41; jp`); read in
    order instead, the same compares in the same NaN forms as P10's fpforms.py / fpsites.py check, the same
    stores (+0x320's record speed, the probe point);
  * vf39 1001dbaa..1001dbed: the order lists +0x14c / +0x160 / +0x164 emptied with `delete` through slot 0
    (push 1): a while loop in the original, a do-while with a reload in ours, the same calls;
  * SimAIShipAttack 1001c0e7 (2 unpaired): the NaN direction of the lead test, the 25.749967 (0x41cdffef)
    speed store present in ours (constcmp: equal constant sets).
  The rest of P10's partial coverage (one-way jccs) is P10.md's review classes (stream room / flag checks of the
  inlined SimPutInt / SimGetInt copies, x87 value bands, null / list tests, switch bounds); for those the
  untaken blocks are 255 of 474 identical, the differing ones by class on a sample (the stream copies differ
  only in ours loading the error flag +0x18 one instruction earlier, CSimSubNet::SerializeState 10028a2b ...).
* **P8 / P9 records (class level).** The unit Init functions' remaining never-reached jccs are the parts'
  lookups behind a found controller (the generated controller faults on both sides) and the game-effects arm
  (+0xB4, P8's side-by-side review); obj_Hydro::Init, vf42@unit_Submarine / unit_Ship (the sonar / periscope
  arms), Shoot / vf33@wpn_Cannon, the Updates of amun_Torpedo / amun_DepthCharge / wpn_Cannon / amun_Shell:
  the untaken blocks are the same code (P8 205 of 253, P9 77 of 112 blocks identical) and the differing ones
  register / stack / branch-layout forms on a sample. One class is provably dead: amun_DepthCharge::Update's
  `p ? p[i] : 0.0` position copies (1001fefa..1001ffa9, 6 unpaired jccs): p = obj + 0x5c (`lea ebp, [ebx+0x5c]`
  at 1001f998) is never NULL, ours copies without the test (constcmp triage).

**What is left WEAK (77 records)**: the AI commanders' world-dependent arms (vf32, vf38, vf37, LeaveFormation,
Detect, vf33, ...), the net Serializes' later stream-room copies, the unit Inits' found-controller paths: no
emulation evidence for those directions; the review above is the evidence (P10's records already say "partial
coverage"; the eosB coverage line now says so for every record with its counts).
