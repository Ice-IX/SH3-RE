### SH3Controllers (P5 records): WEAK records, added runs and reviews (eosB fork B)

Coverage from P5's evidence (`p5/cases.sh`) re-run on b2 (the BirdCtrl fix in), the kbool recorder's logs
`build\eosB\p5\cov\*.jsonl`, plus the runs added here with the generic recorder
(`build\eosB\cov\extra_sh3controllers.jsonl`). 37 records, 336 jccs in the originals.

**Before / after (the original's jccs):** both ways 273 -> 299, one way 46 -> 31, never 17 -> 6; WEAK records
12 -> 6 (of which SearchLightEffect::Action is WEAK only through cov.py counting the scalar deleting destructor that
follows it: Action's own 26 jccs are 25 both ways, 1 dead). **No real difference found.** Every added run is
equal with --fpx off at 0x027f and 0x007f; the runs that differ with --fpx on differ only in the classes already
traced for P5 (fptrace FPTRACE_ROUND=1, see 5b): BirdCtrl::Action (ours' x87 copies of SetRotation's matrix
column and the summed position: x87 arithmetic results, never SNaN; UpdateFlock's double slot), SearchLight
Action (the original's x87 copies of the Normalize'd rays, ours integer moves: x87 arithmetic results), CRadarView
Update (the original's float(int) stack temporaries, exact below 2^24).

Tools: `runs_B.sh` (P5's run lines through `p5cases.sh` with one extra input each, `P5EXTRA`, the generic
recorder `EOSB_COV_LOG`; `allocn N`: an EngAlloc that fails at its N-th call only, a counter at 0x07f00000 and
distinct fresh blocks otherwise), `h_birdctrl_far.py` (P5's h_birdctrl.py plus `pfar`: the player beyond 100 m of
the flock), `p5ec.sh` (coverage mode, `P5EXTRA`, `P5FPXOPT`).

**Added runs (12 cases each unless said, both precisions):**

| record | added | jcc both / one / never, before -> after |
|---|---|---|
| BirdCtrl::Action 10002960 | EngAlloc failing; the player 1000 m away (the hide-birds loop over all ten, the listener call, the far-target arm of mode 2) | 18/8/3 -> 24/4/1 |
| Flag::Action 10007a60 | g_nFlagFrame = sObject::sFrame (the once-per-frame early exit; 100 + 60 cases); EngAlloc failing | 10/6/0 -> 13/3/0 |
| Focusable3DObj copy ctor 10008290 | EngAlloc failing | 2/1/0 -> 3/0/0 |
| Label::FindLabel 1000a470 | GetPrivateProfileInt = 0; empty label text; EngAlloc failing at the 2nd call (inside the loop); each over P5's five variants | 8/3/0 -> 11/0/0 |
| MoveCannon::Action 1000bb20 | FindSubObjectByID NULL (the parent walk) | 8/3/1 -> 10/2/0 |
| CRadarView::Update 1000cd70 | negative sample count, non-positive span | 4/2/0 -> 6/0/0 |
| CRadarView::Init 1000d010 | EngAlloc failing at the 1st / 2nd call; ring count 0 | 15/4/0 -> 17/2/0 |
| SearchLightEffect::Action 1000dd40 | EngAlloc failing at the 1st..4th call | 21/5/1 -> 25/1/1 |
| WaterReflection::BeforeRender 10013540 | first recorded emulation (P5's run was missed by kbool's recorder: equal first bytes); 20 + 40 cases | 0/0/11 -> 3/5/3 |

**Reviewed instead of run** (the same tests on the same operands on both sides by `jccsbs.py`, untaken arms read in
`dis2.py` listings):

* BirdCtrl::Action: `[+0x584]` set (one way), the mode-1 Get() NULL, the mode-2 "target near" flag, the mode-0
  timer > 150 and FindBirdUnit() false arms: each the same member test and the same arm on both sides.
* Environment::BeforeRender: `camera == sCamera::camlist` (a Kernel data import, zero in the emulator); its taken
  arm is `mov al, 1; ret 0xc` on both sides.
* Flag::Action: the broken-link error arm calls WriteMessage through a data-import function pointer: an `err=1`
  run did not finish within its time limit on either side (not emulable), as P5 found; P5.md's reading stands.
* RayTracedHalo::BeforeRender: the ray-hit arm `rtp.hit == target` (sObject::rtp is a Kernel data import that the
  stubbed RayIntersect never writes). Both sides clear rtp.hit, call RayIntersect(1), and then call the halo's vf
  0x2C with flag 1 (hit) or vf 0x30 with flag 0, instruction for instruction.
* SearchLightEffect::AfterRender: the fog save / restore arm (fogtype a data import): the same SetFog pushes of the
  same five imports on both sides (P5.md).
* WaterReflection::BeforeRender: the remaining are the camera reflection test, the geometry loop over
  `[geometry + 0x34]` (0 in the generated geometry), the reflected object (+0x60, NULL in P5's harness), and the
  > 1 clamp of the reflection factor; the same tests on the same fields on both sides.
