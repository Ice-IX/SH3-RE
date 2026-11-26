### Wave-1 images (P1-P4 records): WEAK records, added runs and reviews (eosB fork A)

Scope: the 17 images anim, bezierwaypoint, camerabehavior, cameramanager, effectmanagers, envsim, eventcamera,
filemanager, lipssync, messagenet, missionengine, movietex, particles, sh3sound, simdata, statemachinectl and utils
(155 FUNC-EQ records, 2013 jccs in the originals). The coverage comes from the packages' own evidence re-run on b2
(P1 runs.sh, P2 runall.sh, P3 ev_*.sh, P4 runs*.sh), plus the runs added here.

**Before / after (the original's jccs):** both ways 1691 -> 1735, one way 213 -> 182, never 109 -> 96. WEAK records
29 -> 24. Five WEAK records are now fully covered (IntersectBBwithBB, CMission::operator=, CCountry::operator=,
TVector<CEquipment *>::operator=, and CFakeAction::Execute, now under the 20% one-way line); TopLevelFilter, Animate,
ReportDlgProc and CRandomUnitGroup's copy constructor improved. **No run failed and no real difference was found.**

Tools: `extra.py` (runs listed in `runs_A.txt`, both precisions, --fpx unless the package compared without it
(`#nofpx`), the generic edge recorder; per-run environment with `#env:NAME=VALUE`), `gen_a.py` (P3_GEN
generators gen_sticks, gen_vecobj_null), `h_animate_map.py` (P4's h_animate.py plus a real ship list),
`jccsbs.py` (both sides' jccs aligned by their normalised test, i.e. the field load + cmp / test / fcom + condition;
for every jcc not taken both ways it says whether ours has the same test and the same coverage).

**Added runs (all PASS at 0x027f and 0x007f):**

| record | added | jcc both / one / never, before -> after |
|---|---|---|
| Utils IntersectBBwithBB 10004850 | 600 cases of two long thin crossing boxes (gen_sticks): the 7 edge-cross separating axes decide | 19/7/0 -> 26/0/0 |
| Utils TopLevelFilter 100032d0 | 11 runs: GetModuleFileNameA / _mbsrchr / GetTempPathA / GetFullPathNameA 0, CreateFileA INVALID_HANDLE, GetProcAddress fixed and the procedures returning 0 / 1, DialogBox 1 / 2 / 3 | 4/20/4 -> 13/11/4 |
| Utils ReportDlgProc 10003000 | 5 runs: non-empty dialog strings (--set), GetModuleFileNameA / GetFullPathNameA as code writing "a\b.exe", full path 0 and over-long | 7/6/0 -> 10/3/0 |
| SimData ??4CMission 100162a0, ??4CCountry 10015bf0, ??0CCountry(const &) 10016b50, ??4TVector 100158a0 | empty TVectors (NULL data) in source and destination (gen_vecobj_null; the pairs by --name as P3's ev_sd.sh) | 2/9/0 -> 11/0/0; 1/1/0 -> 2/0/0; 1/0/0 -> 1/0/0; 0/1/0 -> 1/0/0 |
| SimData ??0CRandomUnitGroup(const *) 10010980 | the same with P3_VECS=3f0 | 12/2/2 (unchanged: the remaining are the destination's growth tests) |
| EnvSim SEnvMgr::Animate 1000d8c0 | 80 cases with a real EnvShipList + std::multimap at m_pRoot+0x79C (find@EnvShipMap followed): the fast-generator walk | 42/21/14 -> 55/21/1 |
| StateMachineCtl CFakeAction::Execute 100010a0 | a NULL this (--ecx k:0) | 13/4/0 -> 14/3/0 |

**Not reachable by inputs here: side-by-side review per site** (jccsbs: same test, same field, same order on both
sides unless said otherwise; the untaken branch read in dis2.py listings):

* **SEnvMgr::Init 1000cdf0** (review-only record, 49 jccs, no emulation). 48 of 49 jccs have the same test in the
  same order; the 49th is a branch-layout inversion (`je` / `jne` around the same test). The paths are the
  inline strcmp chain over the children's names (+0x1C), the controller lookups (+0xA0 / +0x24, the sibling
  +0x34) and the ID-manager / messenger slot NULL tests. These are the paths P4b reviewed; the emulation needs a
  scene model and was not attempted in the time box.
* **ShipWake::Action 1000f860** (the 28 never-reached jccs are the first-frame path). An init=0 emulation was tried
  (runs_A.txt first line). It differs only through the harness, so it is not evidence: the local `??_S sMaterial`
  vftable was unnamed (fixed with --name), and the texture pointer stored in the material comes out as an
  unrelated generated value on each side (a stubbed loader / allocation return that the harness does not model).
  The 28 jccs (m_nKeys <= 0, m_pRoot NULL, the strcpy / strcat loops, the key-texture loop and its NULL test,
  the new-results, the four m_bDisplayLayer tests, the face / vertex init loops) have the same tests on the same
  members on both sides; the m_pRoot test is a layout inversion. P4b's review stands.
* **AddUnitsToGroupFromRandomEntry 1000a1b0** (14/19/6). P3's inputs are generic small-int objects, so most cases
  loop alike to the instruction limit. 38 of 39 jccs have the same test in the same order. The untaken paths are
  the country / roster / free-name NULL returns (each returns -1 or erases the roster on both sides), the type
  range 300..306 / category tests (`cmp 0x12c / 0x132`, the same constants) and the escort / first-unit list
  choice. A model of CSimData's roster would be needed.
* **TopLevelFilter** (remaining 11 / 4): the string copies of the empty emulated API buffers, the temp-path
  emptiness test and the MAPI send-mail arm's procedure results; all 28 tests align.
* **ReportDlgProc** (remaining 3): two inline strlen back-edges over one-character buffers, and the
  path-length bound (needs a module path over 244 characters).
* **movietex::Action, CMessenger::BeginBuffers / Update**: P1.md 2.2's reasons hold. BeginBuffers sets m_writing /
  m_error itself before the inlined Serialize (provably dead); Update's write branch can't run (its stream always
  reads); all jccs align.
* **EnvColors GetFloatAt / GetColorAt**: `i - 1 > count - 1` is provably dead (i <= count - 1 by the loop bound);
  t > 1 is a value band. **DeltaT**: the original's always-false second `y < 948` (original bug, P4.md) and the
  index sign. **DaysInMonth**: the year sign in the leap-year modulo (years are never negative).
* **VisualDamage::Action, EnvSim::BeforeRender, DrawStars**: NULL tests of objects / creation results the harness
  always provides, the camera equality test (fucompp). In VisualDamage two call-result tests have another form
  (call through a register vs memory), the same test.
* **CRandomUnitGroup::Load, CWaypointList::Load**: EngAlloc / new results never NULL (P3's bump allocator; both
  builds dereference the result). **CSimData ctor, CFakeAction**: the inline strcmp's equal-prefix continuation.
  **FindInHierarchy**: the recursive result never found in a child.
* **TConfiguratorCtl ??_G 10002510**: the scalar deleting destructor's `this != NULL` test after the member
  destructor (ours folds it). **CSpring::Action, CMechShocksPendulum::OnExplosion**: an fucompp exact-equality test
  that float inputs never meet.

**Record issue found:** SimData 100162a0 / 10015bf0 / 10016b50 carry the report's misbound symbols
(`??_ECUnitNamesList`, `??_ECMissObjID`, `??_ECTrigTonnage`). The pairs the proofs compared are ??4CMission,
??4CCountry and ??0CCountry(const &) (the records' review lines say so). Also, P3's evidence lines for these
three say fpcw 0x027f only; the runs above add 0x007f.
