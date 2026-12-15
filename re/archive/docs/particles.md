# Particles.act: whole-file rebuild from source (first pass)

`Particles.act` (65,536 bytes, no exports; `E:\SH3\vanilla\steam\Particles.act`, identical to the GWX
copy) is rebuilt from source with the recipe of [anim.md](anim.md) / [movietex.md](movietex.md):
compiled source plus import libraries and the CRT, no original bytes. Every function of the plugin
is reconstructed; the property-tree constructors, the dtors, the messages and the helpers match
byte for byte, the large x87 particle/render functions do not yet (register and stack-slot
allocation).

* **Source:** `src/silenthunter_root/silenthunter3/src/Particles/`
  * `FastParticleGenerator.cpp` (`.\FastParticleGenerator.cpp`): the ParticlesProgram vertex
    shader text, FastParticleGeneratorClass (property tree, lines 337-408), FastParticleGenerator;
  * `ParticleGenerator.cpp` (`.\ParticleGenerator.cpp`): ParticleGeneratorBase, ParticleGeneratorClass
    (lines 75-218), ParticleGenerator, the particle updaters;
  * `FastParticleGenerator.h`, `ParticleGenerator.h` (`__FILE__` `e:\ubi_projects\...\src\particles\*.h`,
    included relative to the TU; Clone/CreateInstance on lines 106/125 and 184/205);
  * `Placeholder.cpp` (fourth C++ object of the Rich header), `build.json` (`"image": "particles"`).
* **Function check:** `sh3match.py` on `FastParticleGenerator.cpp` **12/19**, `ParticleGenerator.cpp`
  **15/23** (`// FUNCTION: PARTICLES 0x...`; header-inline functions annotated at the file ends).
  Byte-identical in addition, but misbound by sh3match: ~ParticleGenerator (0x10006680).
* **Rebuild:** `python re/tools/relink.py re/layouts/particles.py`: **41,252 differing bytes**, same
  file size, same Rich header (entries and order), section addresses and raw sizes, import DLLs and
  imported names/hints, `.data` identical except the three `.CRT$XCU` pointers.
* **Test:** `re/tests/test_relink_particles.py` (byte identity expected failure; residue bound;
  headers/imports/.data structural checks).

## What the DLL contains

| class | role |
|---|---|
| `ParticleGeneratorBase : sRenderController` (0x98, class 0xb056fa34, abstract) | run mode, life time/age (`m_fAge` 0..1, RUN_STOP/LOOP/INFINITY), global scales, wind, emission area, density modifier (`owner->Message(0xd, &m_fDensity)`) |
| `FastParticleGenerator` (0x100, class 0x39eeeba5) | "FastParticleGenerator": bitmap particles as point sprites in an `sPointSpriteGeometry` ring buffer per description (`FastBitmapParticle`, 0x190); the motion is computed by the `ParticlesProgram` vertex shader (constants c0-c43 loaded in BeforeRender) |
| `ParticleGenerator` (0x110, class 0x2d4176a5) | "ParticleGenerator": CPU-simulated bitmap particles (`BitmapParticle` 0x264, particle 0xd8: aligned quads, sequences, spin, random motion) and object particles (`ObjectParticle` 0x190, particle 0x68: clones of an sObject); lists linked by byte offsets; drawn with `sCamera::DrawPrimitive` |
| `FastParticleGeneratorClass`, `ParticleGeneratorClass : CRuntimeProps` | the property trees; the FPG class's Message(0, colour) sets the ship wake colour |

## Toolchain and link

* cl 13.10.3077 `/O2 /Ob1 /MD /W3`, defines `KERNEL_DEFER_OPERATORS`, `KERNEL_PLAIN_SMATERIAL_CTOR`
  (the function-local static sMaterials call the cached ctor), `PROPERTY_NOINLINE_GROUP_CTORS`.
* link 7.10 `/DLL /OPT:REF /BASE:0x10000000 /NODEFAULTLIB`: `FastParticleGenerator.obj
  ParticleGenerator.obj Placeholder.obj Kernel.lib kernel32.lib property.lib msvcrt.lib`
  (kernel32 right after Kernel.lib gives the Rich order 93/2179 before 93/3077). Timestamp 0x42AE9A2F.

## What had to be reproduced

| feature | how |
|---|---|
| the two property-tree constructors (4 KB, 8 KB) | generated: `re/tools/pt_props.py <ctor>` recovers the tree by symbolic execution of the all-allocations-succeed path (EngAlloc line, class, arguments); `re/tools/pt_gen.py` writes the nested `new(__FILE__, __LINE__) CxxxProp(...)` expression with each `new` on its line and `OFS(T, m)` offsets (groups `{Value, Variation, OverLife[n]}` become `FastParticleParam`/`ParticleParam`) |
| their register allocation (the group/array child kept in its alloc register) | `PROPERTY_NOINLINE_GROUP_CTORS`: CGroupProp/CArrayProp get `__declspec(noinline)` in-class ctor bodies in property.h's client view (like CCopyProp/CListProp); both ctors then match exactly |
| `??_G` of the property classes in property.h class order, at the start of the end phase | `operator delete` defined at the end of each TU |
| MatVec, Random, OverLife: cdecl calls, no custom register convention | `inline` (COMDAT) instead of `static`; MatVec stores `out[2], out[0], out[1]` from locals; `if (a >= b) return b;` |
| EngAlloc lines 439, 659-682 (FPG) and 241/245, 320, 435/438 (PG) | source order differs from emission order: deferred functions (copy ctor, Update/Action, CreateParticles) sit early, in-place ones (BeforeRender, OverLife, InitParticle, Message; ~PG, updaters) after Action; the base class constructors are at the top of ParticleGenerator.cpp |
| geometry subclasses' vftables emitted with Action | implicit default constructors (no in-class ctor body) |
| function-local static materials / guard bits / atexit order | declared in Action in guard order (transparent first) |
| vertex program, ship wake colour, scene colour, default keys (.data order) | file-scope definitions in definition order |

## Residue (41,252 bytes, same size)

* Not matching (register/stack-slot allocation, x87 scheduling): FPG BeforeRender (157/903 lines),
  Update (224/372), Action (70/523), Message (64/195), InitParticle (5/254: one x87 pop); PG
  UpdateBitmapParticle (411/869), UpdateObjectParticle (335/440), BeforeRender (449/637), Action
  (7/417: one fxch); constructors' store order (FPG/PG ctor, base ctor: the vptr/owner store
  scheduling, codegen-recipes item 2), copy ctors (register choice).
* Function order: the FPG constructor, copy constructor and destructor and the PG base class
  functions are emitted in place in ours, in the end phase in the original (they wait for the
  implicit `~ParticleGeneratorBase` there); ICF survivors and the Kernel/property/MSVCR71 IAT order
  follow from that. `re/tools/pt_icf.py` has the wanted ICF survivors.
* **ICF (2026-11-02, `icf_want_from_image.py particles`): 2 of 4 groups wrong.** `Reset` (the
  original keeps ParticleGenerator's copy, 0x10006ac0) and the `??_G*GeneratorClass` pair calling
  `??1CRuntimeProps` (the original keeps FastParticleGeneratorClass's, 0x100036e0; the audit used
  to accept ParticleGeneratorClass's because it matched `??_GCGroupProp`/`??_GCArrayProp` with the
  import masked). Modelling both objects in the original's function order
  (`icf2_search.py particles --orig`) gives the right `Reset` survivor: it follows from the
  emission order above. The `??_G` group stays wrong in that model too; open.
* Sizes of the non-matching functions move everything after them (.text is 0xe0 shorter).

## Tools

`pt_funcs.py` (function inventory), `pt_props.py`/`pt_gen.py` (property trees), `pt_try.py`
(variants in a scratch tree copy: `--sub/--re/--subfile`, `--fn SYM@ADDR` scores, `--show`,
`--order`), `pt_icf.py` (linkicf what-if); `an_diff.py particles`, `an_place.py particles`.

## literal_scan pass (2026-11-04)

`tools/literal_scan.py particles`: 1 suspect, **left open**. InitParticle 0x10003050 rotates by `Random32() * 2^-32 * 2pi`. The original multiplies twice, by qword 2^-32 and then qword (double)6.283185f (0x40c90fda); cl folds our `R * (1.0 / 4294967296.0) * TWOPI` into one constant. `TWOPI * (Random32() * (1.0 / 4294967296.0))` with `TWOPI` 6.283185f gives the original code (InitParticle 63% -> 80%, 0 suspects). But the blob relink then goes from 41,252 to 42,059 (KNOWN_RESIDUE 41,252, shift), so it was reverted. Apply it together with a residue refit.
**Applied 2026-11-04** (coordinator decision: correctness wins over a positional residue number). `TWOPI` is now 6.283185f and the rotation is `TWOPI * (Random32() * (1.0 / 4294967296.0))`. literal_scan particles: 0 suspects; FastParticleGenerator.cpp is still 12/19. The relink is 42,059 differing bytes, and KNOWN_RESIDUE was re-bound from 41,252 to that. The increase is a positional shift, not a regression.

## gap2 annotations (2026-11-04)

`tools/gap2_unannot.py`; 6 exact matches annotated, all MATCH: `??_GFastParticleGenerator` 0x100046a0 and
`??_GParticleGenerator` 0x100081d0 (same bytes, told apart by the dtor call), the class globals' `$E`
initializers 0x10009e80 / 0x10009ea0 and their atexit thunks 0x10009ef0 / 0x10009f30.  sh3match 27 -> **33**
of 48; residue unchanged.  Not annotated: the ParticlesProgram initializer 0x10009e40 and its thunk 0x10009ec0:
exact bytes, but sh3match infers ParticlesProgram at 0x1000e0d4 (from the DIFF 0x10002120) instead of
0x1000e07c and reports a relocation error (open).

## cbp pass (2026-11-04): /Yu test

Kernel.h in a precompiled header (StdAfx.obj in Placeholder.obj's slot; no `KERNEL_DEFER_OPERATORS`, no trailing
`operator delete` in the TUs, no own placement new in ParticleGenerator.h) gives exactly the current emission order
(16 of 48 functions out of place, `tools/cbp_order.py`) and residue 42,058 on a scratch copy, against 42,060 for
the copy's baseline. Every other PCH content tried gives the same order (41,981..42,062). So /Yu is an
equivalent explanation of the `??_G`-at-the-end-phase fit: `operator delete` as a PCH inline gets its IL at the
end of the TU. It was not applied: there is no order or residue gain, and it would replace one fitted
construct with another (pch-survey.md, "cbp pass"). `layouts/particles.py` links StdAfx.obj when build.json has a
`"pch"` block.

## cbr pass (2026-11-10)

* **Logic fix:** FastParticleGenerator::Message 0x100033d0, message 0x4a342cbd (shift every particle by a
  vector): the original reads the vector pointer from `p2` (`mov edi, [esp+0x18]` after three pushes) and reuses
  p2's slot for the loop counter; ours read `p1`. Now `float *d = (float *)p2;` (still DIFF: branch layout and
  the `push edi` placement; the size gap is 17 bytes).
* **InitParticle** 0x10003050 (881 of 885 bytes, 11 instructions differ): the remaining difference is the x87
  "third operand" pattern of camerabehavior.md ("cbr pass"): `dir[2] += v[2] * s` with `s` dying there; the
  original keeps `s` and pops it (`fld / fmul st(1) / ... / fstp st(0)`), ours consumes it with `fmul dword
  [v2]`. Loops (`int i`), operand order, a row pointer to `v`, the member `p->m_Dir` and a temp array do not
  change it.
* **x87 pass (2026-11-10): InitParticle MATCH** with `double s = fastsin(a);` (codegen-recipes item 32: a scalar
  kept on the x87 stack and popped is a `double`). FastParticleGenerator.cpp 15/22 -> 16/22; relink 42,059 ->
  **42,056** (KNOWN_RESIDUE still 42,059). The same `sn` block in ParticleGenerator.cpp's UpdateObjectParticle /
  UpdateBitmapParticle takes the original's shape with `double sn`, but was not applied (register-bound functions,
  scores -2 / +4 lines).
* Residue 42,059 unchanged (KNOWN_RESIDUE kept); order 16 of 48 out of place (unchanged); ICF
  (`icf_want_from_image.py particles`) still 2 of 4 groups wrong (Reset, the `??_G*GeneratorClass` pair).
  `literal_scan.py particles` 0 suspects, `retscan.py particles` 0 hits; `gap2_unannot.py`: only the known
  ParticlesProgram initializer 0x10009e40 (not annotated, see "gap2 annotations").
* Not reached: the big generator/render bodies (UpdateBitmapParticle +109 bytes, PG BeforeRender +46, FPG
  Update +38) and the end-phase order.
* `ss_funcs.TARGETS` now has `particles`, so `cb_try.py particles ...` and `scs2_sizes.py particles` work.

## rb pass (2026-11-10): item 32 in the update bodies

* **UpdateBitmapParticle 0x10006cb0 and UpdateObjectParticle 0x100079a0** (both still DIFF: register choice and
  frame offsets). Their emission block is InitParticle's, with two doubles (codegen-recipes item 32):
  * `double sn = fastsin(a);` gives the `sn` block and its `fstp st(0)` after `dec eax`.
  * `double r = Random(0, 1.0f);` gives the `a = area1 * K * r` block: `fld [area1] / fmul K / fmul st(1)`, then
    `r` is popped after the push (ours used to consume `r` with `fmul [area1]`).
  * The radius product keeps the original's `fld st(0) / fmul [area0]` only with a narrowing cast,
    `float rr = (float)r * g->m_EmissionArea[0];` (FITTED). Without the cast, cl widens `area0` with `fld m32 / fmul st(1)`.
  * Instruction diffs (pt_try): UpdateBitmapParticle 411 -> 399 (of ~870), UpdateObjectParticle 335 -> 331.
    Sizes +8 each, toward the original (UpdateBitmapParticle was 109 bytes short, UpdateObjectParticle 7).
* Relink residue 42,056 -> **41,902** (KNOWN_RESIDUE 41,902). `literal_scan.py particles`: 0 suspects;
  `retscan.py particles`: 0.
* **PG BeforeRender 0x10008f40:** the original has the pattern too. The first `VecScaleAdd(color, amb, -1 -
  factor, One)` keeps the scale on the stack, keeps `color[0]` in a register for the second call, and pops
  both with two `fstp st(0)`. A `double k` parameter of `VecScaleAdd` does not give it: `One[k]` is then
  widened into qword temporaries. Not applied. **FPG Update** has no such block.
* Fitted, not recovered: the `(float)` cast on `r` in both `rr` products.

## cps pass (2026-11-10): PG BeforeRender's VecScaleAdd

* **PG BeforeRender 0x10008f40** (still DIFF, register-bound; 2,623 of 2,660 bytes, was 2,614; instruction diffs 478 ->
  430): the first `VecScaleAdd(color, amb, -1 - factor, One)` now has the original's block exactly: the scale kept on the
  x87 stack (`fld amb0 / fmul st(1) / fadd One0`), `color[0]` kept for the second call, both popped with two
  `fstp st(0)`.  Form: `VecScaleAddD(float (&o)[3], float (&a)[3], double k, float (&b)[3])` with
  `o[i] = (float)(a[i] * k) + b[i]` (FITTED): the `double` parameter keeps the scale (codegen-recipes item 32), the
  narrowing cast keeps `fadd dword [One]` (without it cl widens `One[k]` into qword temporaries, the rb pass's result).
  A `double` local at the call site with the statements written out the same way gives the same block (ratio 0.521 against
  0.520); a `double` local passed to the float `VecScaleAdd` is narrowed again (no keep).
* Relink residue 41,902 -> **42,028** (KNOWN_RESIDUE 42,028): positional, BeforeRender grows 9 bytes toward its original
  size.  `literal_scan.py particles` 0, `retscan.py particles` 0, `gap2_unannot.py`: only the known ParticlesProgram
  initializer.  Order (16 of 48 out of place) and ICF (2 of 4 groups wrong) unchanged.
* **UpdateBitmapParticle 0x10006cb0** (3,216 of 3,310): examined, not changed.  The wind block keeps `wc` (+0x170) in a
  register and `ic` (+0x174, then `-fall` in the same slot) in memory, reloaded at every use; ours the reverse, and the
  original keeps the summed `v[0]`/`v[1]` on the x87 stack across statements and pops them late.  `tools/cps_align.py
  particles ... --loose` lists the structural blocks (the largest: 8 and 5 instructions in that block).
* **FPG Update 0x10003930** (372 of 383 instructions): the original has an inlined `repe cmpsb` (4 bytes at `esi-0x10`
  against address 0, result unused) before the description loop, and `ebx`/`ebp` swapped; the source of the compare is not
  identified.
* **End phase / ICF:** the ParticleGeneratorBase constructors and the FPG constructors/destructor wait for the implicit
  `~ParticleGeneratorBase` in the original.  The new Kernel.h opt-in `KERNEL_CTL_DTOR_SPEC` (in-class noinline
  `~sRenderController`) was tried on a scratch copy: order and matches unchanged, so it is not what defers them.
* Fitted, not recovered: `VecScaleAddD` (name, the double parameter and the `(float)` casts).

## cbo pass (2026-11-10): the end phase and the implicit ~ParticleGeneratorBase

Nothing applied to the tree; relink residue 42,028 (KNOWN_RESIDUE unchanged), order 16 of 48 out of place.
**ICF now: 0 of 4 groups wrong** (`icf_want_from_image.py particles --all`: Reset keeps ParticleGenerator's 0x10006ac0,
the `??_G*GeneratorClass` pair FastParticleGeneratorClass's 0x100036e0; `pt_icf.py` 8/8).  The "2 of 4" of the Residue
section dates from 2026-11-02; the sizes of the later passes changed the qsort (link710-icf.md), not a source form.

* **Probe** (`re/experiments/cbo/probe_impl_dtor.py`, cl 13.10 /O2 /Ob1): `D : B : R` with B's destructor implicit and R
  dllimport.  c1xx generates `~B` right after its *first* user (D's ctor through the unwind edge, or ~D if it comes first):
  that one function is deferred, every later user is compiled in place.  Unchanged by /EHsc, by R's destructor being
  inline/noinline/non-imported, by an abstract base, and by a PCH holding the class header (Particles StdAfx.h with
  ParticleGenerator.h / both headers / Kernel.h+property.h+ParticleGenerator.h: order unchanged, 16).  This is our FPG
  object exactly (the ctor waits, copy ctor and dtor in place).  So the original's three deferred functions (ctor, copy ctor,
  dtor) cannot wait for a plain implicit `~ParticleGeneratorBase`.
* **What does reproduce it** (probe `chain2`): a *chain of two* implicit destructors.  When `~B` calls another implicit,
  non-imported destructor (`~R`), c1xx generates `~R` after `~B`, so `~B` itself is deferred and *every* user of it waits for
  the end phase.
* **Variant (FITTED, not applied):** ParticleGenerator.h line 114 `struct PGLeaf { ~PGLeaf() {} }; struct PGHolder { PGLeaf
  l; };` and line 139 `bool m_IsDensityModifierActive; PGHolder m_Holder; // +0x94` (the empty member sits in the padding
  0x95; size 0x98 kept, no line moves).  Code unchanged (MATCH set identical to an unmodified scratch copy, 30 = 30), order
  **16 -> 11** (FPG 5 -> 3: the in-place part is now exactly the original's, MatVec .. Message; PG 11 -> 8: the PGBase ctor,
  the PG ctor, CreateParticles .. CreateInstance in the end phase), relink **42,029 -> 40,202** (scratch).  Not applied: the
  holder type is invented, the ICF audit goes from 0 to **1 group wrong** (Reset: FPG's copy kept; `pt_icf.py` 4/8), the two
  new dead `ret` COMDATs per object (`??1PGHolder`, `??1PGLeaf`) are ICF nodes the original need not have, and the order is
  still not exact: the FPG ctor lands in sweep 2 (after Clone; the original has it first in the end phase, so `~PGBase` was
  generated before line 413 by a user that emits nothing), and both copy constructors (PGBase 0x10008080, PG 0x100081f0)
  stay in place (the original defers them too, so they wait for something of their own).  A base/member of the original
  whose implicit destructor is non-trivial but emits no code (e.g. a member class with an empty user destructor) is the
  structure to look for; the binary attests only the order.
* Tools: `cbo_scratch.py` (cbp_scratch with its root in build\tmp_cbo).

## rsw pass (2026-11-10): recipe sweep over the remaining DIFFs

sh3match **34 -> 37 of 48** (FastParticleGenerator.cpp 16/22 -> 17/22, ParticleGenerator.cpp 18/26 -> 20/26; no MATCH lost),
relink residue 42,028 -> **42,025** (KNOWN_RESIDUE re-bound to 42,025), order 16 of 48 out of place (unchanged), ICF 0 of 4
groups wrong (`icf_want_from_image.py particles --all`; `pt_icf.py` 8/8), `literal_scan.py` 0, `retscan.py` 0.  No logic fix
(no behaviour change in this pass).  Runner: a scratch tree copy with a "move one statement" / permutation search and a
variant list scorer (codegen-recipes item 40's method; scratch, removed).

**Applied (all FITTED source forms, marked in the source):**
* **ParticleGeneratorBase ctor 0x10007f70 MATCH** (74 bytes -> 0): `for (int i = 2; i >= 0; i--) m_LocalWind[i] = 0;` and the same
  for `m_GlobalWind` (were `a[0] = a[1] = a[2] = 0;` chains).  The chains gave the original's `[2], [1], [0]` stores but hoisted
  `lea edx, &m_fDensity` / the density store and the `owner` test above the winds; the descending loops keep them after the winds,
  as in the original.  Only GlobalWind as a loop also matches; both are loops for consistency.  An ascending loop: 4 bytes.
* **ParticleGenerator ctor 0x10008160 MATCH** (28 -> 0): the same descending loops for `m_WorldWind` / `m_Velocity`; they put the
  vptr store right after `m_pOwner = owner` (the original's `mov [esi+0xc0], edi / mov [esi], vftable`), where ours had sunk
  it to the end.  A greedy statement-order search (72 variants), an init-list `m_pOwner(owner)`, memset and ascending loops: no.
* **FastParticleGenerator ctor 0x10003720 MATCH** (66 -> 0): the same loops (vptr store after `m_SphereRadius`).
* **FastParticleGenerator::Message 0x100033d0** (517 -> 421 byte diffs, still DIFF): the handler is one `if / else if` chain with one
  final `return 0` (the 1000 arm keeps `return n`).  This gives the original's edi save (`push edi` before the 1001 test's `jne`,
  `pop edi` in the 1001 arm, the 0xb858fe17 arm reading p1 at `[esp+0x14]`).  `switch` forms compile to a compare tree (not the
  original's sequential compares); per-arm returns give our old code.  Remaining: the three vertex-shift loops.  In the original
  the first two inner loops are aligned (`jmp` over `lea esp,[esp] / mov edi,edi`) and reload `b->m_nFirst` at the loop top
  (`mov eax,[esi+0xe0] / mov edx,[esi+0xe8] / add eax,ecx / add eax,edx`), the bottom test reading it from memory
  (`mov edx,[esi+0xe4] / sub edx,[esi+0xe0]`); ours keeps `m_nFirst` in a register across the back edge and the loop is not padded.
  Tried without effect: index term orders, `int k` index local, a `float *lp` / loop / `x = x - d` form for `m_LastPos`, vertex
  helpers (`FpgShift(v, d)`, `FpgShift2(vertices, k, d)`), the cond as `(int)(..)` / reversed.  `m_pBitmapParticles[i].m_nFirst`
  in the body gives the reload and the padding but loads the array base too (+16 bytes): so the original's body reads the field
  through an expression cl does not CSE with the loop test; not found.

**Measured, not changed:**
* **FPG copy ctor 0x100037d0 (36) and PG copy ctor 0x100081f0 (90):** the only difference is the inlined `memcpy`'s saved count
  register (original `mov edi, eax / mov eax, ecx`, ours `mov edx, ecx / mov edi, eax`; in the PG copy ctor only the first memcpy,
  the second is `edx` in both) and the scratch-register rotation that follows.  Greedy statement order (FPG: 132 variants; best
  27 -> 11 instruction lines but 33 bytes, `m_bInit` first, not the original's store order), descending/ascending WorldWind loops
  (31/85 bytes), a Velocity copy loop, `memcpy(m_p = EngAlloc(..), ..)`, a pointer local for the allocation, `sizeof * n` orders,
  casts, the second loop's spellings (PG): none.  A 0..63 typedef ordinal sweep after the includes (item 11) is flat for the copy
  ctor, Message, InitParticle and Update (not an ordinal tie).  Deferring the FPG copy ctor to the end phase (through a TU-local
  `inline PtCopy` defined after Message; verified compiled after Message) leaves its code unchanged, so the original's end-phase
  position is not what picks `eax`.
* **PG Action 0x10008960** (417 instructions, one missing `fxch st(1)` + padding; the 691 bytes are positional): in
  `v[k] *= (dt > 0 ? s_fInvDt : 1.0f)` the original multiplies `v2 * k` (`fxch st(1) / fmul st(1)`), ours `k * v2`.  Operand order
  in the source, `v[k] = v[k] * k`, a loop, a `float`/`double` local (double: 13 lines), an if/else, a FPG-style `VecScale` helper
  (with the ternary as argument or a local): no.  **FPG Action 0x10003eb0** has the same block (`VecScale(d, d, ...)`): the original
  `fxch st(2) / fmul st(2) ... fmulp st(1)` consumes the scale at its last use, ours copies it (`fld st(0) / fmul st(3)`) and pops
  the old `d[2]`.  A float/double local, `<=` ternary, `d[k] *= k`, `VecScale2`: no (double: 70 -> 64 lines, the block unchanged).
  FPG Action's other differences are scheduling around the geometry EngAllocs (`mov [edi+0x60], eax` / `[edi+0x38]` stored before
  the next argument load in the original); permuting the non-EngAlloc lines 677-680: no effect.
* **FPG Update 0x10003930** (1194): the original's loop IV is `bmp + 0x14` (`add esi, 0x14`, spilled to the `bmp` slot) with
  `b = esi - 0x14` (`lea ebp, [esi-0x14]`) and `this` in ebx; ours walks `bmp++` with `this` in ebp.  `b = &bmp[i]` / `bmp + i`
  give the original's prologue registers and size (1398 of ~1408 against 1355) but bias the IV at +0xd4 (m_nParticles); the
  `!m_bInit` block through `bmp[i].` (item 43) keeps it there.  Not applied (instruction lines 224 -> 262).  (The `repe cmpsb` the
  cps pass could not place is the `strcmp(b->m_Name, "btf")` debug test, already in the source.)

**End-phase lead (cbo pass's PGHolder/PGLeaf chain), re-measured on a scratch copy with the new constructors:** order 16 -> 11,
relink 42,025 -> 40,193, ICF **1 group wrong** (Reset: FastParticleGenerator's copy kept, the original keeps ParticleGenerator's
0x10006ac0).  Same verdict as the cbo pass: the holder type is invented, the ICF audit breaks, the FPG ctor and both copy ctors
stay misplaced; not applied.  Kernel.h checked for a natural chain: Particles.act imports `??1sRenderController`, so
sRenderController's destructor is user-declared and imported (not an implicit one, unlike Kernel's `??1sController`), and
ParticleGeneratorBase / FastParticleGenerator have no class-type members; no natural second implicit destructor exists in the
reconstructed headers.

**Next levers:** the copy ctors' memcpy count register (look for another copy form: a helper of the Kernel/Utils headers, a
struct-array copy); Message's loop-top reload of `m_nFirst` (what reads it without CSE); the `v * k` operand order of the two
Action scale blocks (same root cause in both TUs); FPG Update's IV bias (+0x14 = m_MaxParticles); the register-bound x87 bodies.

## sw2 pass (2026-11-10): second recipe sweep

sh3match **37 -> 40 of 48** (FastParticleGenerator.cpp 17/22 -> 18/22, ParticleGenerator.cpp 20/26 -> 22/26; no MATCH lost),
relink residue 42,025 -> **41,966** (KNOWN_RESIDUE re-bound), order 16 of 48 out of place (unchanged; `cbp_order.py`), ICF
0 of 4 groups wrong (`icf_want_from_image.py particles --all`; `pt_icf.py` 8/8), `literal_scan.py` 0, `retscan.py` 0,
`gap2_unannot.py`: only the known ParticlesProgram initializer.

**Logic fix (data):**
* **~ParticleGenerator 0x10006680 MATCH** (0 byte diffs, 2 reloc errors before).  Both report `sprintf`s pass
  `obj->name ? obj->name : "?"`, not `""`: the original's operand at +0x57 and +0xe3 is 0x1000c38c, the bytes `3f 00` right after
  the "Generator:%s, Particle:%s, MaxParticles:%d" literal.  Our `""` had been pooled with the property tree's `CCopyProp("")`
  names (0x1000b7ae), which is what the two reloc errors were.  The report text for an unnamed generator changes from "" to "?".

**Natural form (evidence, not a register fit):**
* **FPG copy ctor 0x100037d0 and PG copy ctor 0x100081f0 MATCH.**  The allocations are array `new`s,
  `m_pBitmapParticles = new(__FILE__, __LINE__) FastBitmapParticle[other.m_nBitmapParticles];` (and BitmapParticle /
  ObjectParticle in the PG ctor), through ParticleGenerator.h's inline `operator new(size, file, line)` (no `operator new[]` is
  declared, so cl uses the scalar placement form; the code is still `EngAlloc(n * sizeof, file, line)`).  The inlined operator's
  return value is a temp of its own, and that is what moves the inline memcpy's count save from `mov edx, ecx` to the original's
  `mov edi, eax / mov eax, ecx` (and the scratch rotation after it).  Every spelling of the memcpy itself (casts, `this->`,
  `&p[0]`, sizeof forms, size_t/int/unsigned counts, inline or template copy helpers, `memcpy(p = EngAlloc(..), ..)`, a `memcpy`
  wrapper that returns `memcpy(EngAlloc(..), ..)`) gives the same code: the count register is not decided at the memcpy.  Probe:
  `re/experiments/sw2_particles/memcpy_new.cpp` (A0 EngAlloc: `mov edx, ecx`; A1 array new: `mov eax, ecx`).  The image shows
  why the memcpy spelling cannot matter: SimData 0x1000efb0 contains two copies of the same inlined `TVector::resize`, one with
  each form, decided by the register state before them.
* With the memcpy fixed, the last differences were the WorldWind zeros: `for (i = 2; i >= 0; i--) m_WorldWind[i] = 0;` (the ctors'
  FITTED loop form, item 40) keeps the FPG `m_Velocity[2]` store before the zeros and places the PG `pop edi` after them.

**FITTED (marked in the source):**
* **FPG Action 0x10003eb0** (still DIFF; 784 -> 298 byte diffs, 97 -> 32 differing instructions):
  * `{ float &mx = sPointSpriteGeometry::fMaxPointSize; if (m_MaxParticleSize > 0) geo->maxSize = m_MaxParticleSize > mx ? mx :
    m_MaxParticleSize; else geo->maxSize = mx; }`: the original loads the import pointer once before the test (`mov ecx,
    [__imp_fMaxPointSize]` between `fcomp` and `fnstsw`) and the else arm copies through it (`mov edx, [ecx]`).  This one temp
    less also fixes the scratch-register rotation of the whole block after it (CreateDrawList vtable load, bbox stores, the
    `_unk_0xa8` store, the m_LastPos copies).  A nested ternary, `<=` forms and swapped operands do not; a `float *` local does
    the same as the reference.
  * `geo->_unk_0x64 = new(__FILE__, __LINE__) int[geo->numVertices];` (element type FITTED; an array new as in the copy ctors):
    the original stores `geo->vertices` right after its call.  The texCoords store (`mov [edi+0x60], eax` right after the call in
    the original, sunk below the next pushes in ours) did not follow any form: new float/char arrays, statement permutations of
    the texCoords block (59 variants).
* PG copy ctor: the WorldWind loop reuses `i`; FPG copy ctor: `for (int i = 2; ...)`.

**Dead ends (this pass):**
* **FPG Message 0x100033d0** (loop-top reload of `b->m_nFirst`): `*&b->m_nFirst` in the index or the test, a cast of `b`,
  `&g->vertices[..][0]`, a `float (&v)[3]`, pointer arithmetic, index orders, `(..)` around the bound, `j + first < last`,
  `v[k] = v[k] - d[k]`, element statements on `g->vertices[..][k]`, a `vt`/`k` local pair, a k loop, `continue`, a while loop:
  all keep m_nFirst across the back edge (only the k-loop and element forms change size, worse).  FPG Action's three tc loops
  (same shape) already reload it; their remaining difference is only which of ebp/edx takes m_nFirst and m_nBase, and integer
  index term order is canonicalised (6 orders, identical code).
* **The `v*k` operand order** (both Actions): FPG `VecSub(d, obj->world.t, m_LastPos)` turns ours into PG's original sequence
  (`fxch st(1) / fmul st(1) / fstp st(2) / fstp st(0)`), not FPG's; explicit `d[k] = d[k] * k`, a loop, the stores in other
  orders: no.  PG: 3-argument VecSub/VecScale helpers, VecCopy + VecSub: no change.
* **FPG Update 0x10003930** (IV bias): the bias is the cost choice among the IV's field offsets (with `&bmp[i]` every b access
  counts and a high offset wins: +0xd4, +0xd8, +0xe0 or +0xf0 depending on the init block's statement order, 91-variant move-one
  search, never +0x14).  The original's IV is used only in the `!m_bInit` block and is spilled to bmp's argument home, b being
  `IV - 0x14` in ebp.  A separate stepping `b` with the init block through `bmp[i].` gives a low bias (+0x2c; with only
  m_MaxParticles through `bmp[i]`, +0x14 but as a second IV); `bmp[-1].`, `(bmp - 1)->`, `bmp[0].` with `bmp++` in the for: no
  bias.  Not applied (all worse than the current 261 differing instructions).

**Fitted, not recovered:** the `mx` reference in FPG Action, the int element type of `_unk_0x64`'s array new.

**Next levers:** the FPG texCoords store (one more temp before `mov [edi+0x60], eax`; maybe another inline wrapper);
look for other inline-temp effects (array new / inline operator) in the remaining DIFFs that differ only in a scratch-register
rotation after an allocation; Update's IV (a form whose init block accesses are a separate IL expression merged with b); the
Message loop-top reload; the register-bound x87 bodies.
