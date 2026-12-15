# VC7.1 /GL + /LTCG: what link-time code generation changes (cl/link 13.10/7.10.3077)

Kernel.dll's 12 game objects were compiled with /GL and linked /LTCG ([kernel.md](kernel.md)). This
file records what experiments with the real toolchain showed, and the matcher built on it
(`re/tools/ltcgmatch.py`).

Experiments: small TUs compiled `/O2 /MD /W3` with and without `/GL`, linked
`/DLL /OPT:REF /NOENTRY /MAP` (+ `/LTCG`), functions compared by map symbol. The scratch drivers
were throwaway; every finding below was also confirmed on Kernel.dll itself.

## 1. Code generation

* **Without cross-TU effects, LTCG code equals the /GL-less /O2 code byte for byte** (relocated
  fields aside). Every function that neither inlined nor was inlined across objects came out
  identical: member functions, ctors/dtors, `operator=`, loops, switches.
* **Differences come from three sources only:**
  1. **Cross-TU inlining.** LTCG inlines *non-inline* functions of other objects, and far more
     aggressively than /Ob1. A 220-byte function was inlined into every caller that passed
     constants. In Kernel: `Random32` (math TU) into `sRuntimeInstance`'s copy ctor,
     `sAutoList::Remove`/`Link` (runtime TU) into header inlines of the first object, `EngFree`
     and `EngAlloc` almost everywhere (which is why most `__FILE__`/`__LINE__` arguments vanished:
     only 3 EngAlloc calls survive, one with `.\Object.cpp`, line 214).
  2. **Custom calling conventions for functions with global linkage** that are neither exported
     nor address-taken: arguments move to registers (`Big(int *p, int n)` got `n` in ebx;
     `operator delete[](void *)` got `p` in esi — Kernel's 0x10001060; `FUN_1000c5e0` takes
     eax/ecx/edx + stack). `static` functions already get such conventions from plain /O2
     (a static helper got edx/esi in both builds), and LTCG leaves them as they are.
  3. **Which copy of an inline/compiler-generated function exists**, and whether a small inline
     callee is inlined (e.g. Kernel's ??_E call EngFree out of line through the inline scalar
     `operator delete`, while delete[] is an out-of-line function with EngFree inlined; this
     decision is not reproduced yet, see Open items).
* An exported function is never re-conventioned. When it is also inlined everywhere internally,
  only the exported copy remains (no private clone was observed).
* **/GS** works as usual. The cookie is placed only where cl sees a "buffer": an explicit `char`
  padding array in a struct makes every local of that struct a GS buffer. Kernel's
  `sStdIDFinder` must use implicit padding, otherwise FindByID & co. gain a cookie.
* **Dynamic initializers are partially evaluated:** `static sHashTable bindhash(10, 3)` became
  .data `{vftable, 10, 3, 0}` at 0x100686c4; only the EngAlloc+memset and the atexit
  registration were left in the `$E` initializer (0x100479e0).

## 2. Function order in .text

* **Objects are emitted in command-line order**, each object's functions contiguous.
* **Inside an object: IL order, which is source order**, with inline and compiler-generated
  members (in-class inline bodies, implicit copy ctor / `operator=`, `??_E`/`??_G`,
  `` `default constructor closure' ``) emitted **at the class definition point**, class by
  class: e.g. `GetClassID, IsKindOf, …, ??0(copy), ??4, ??_E` for each class in header order.
  * Unlike plain cl ([cl-emission-order.md](cl-emission-order.md)), **nothing is deferred to the
    end of the object**: a `??_E` whose `operator delete` is defined later, or a function calling
    a later inline, stays at its source position.
* **COMDATs (inline functions) come from the first object in link order that has them.** Kernel's
  first object therefore holds all shared header inlines (0x100010b0–0x10004580).
  * cl only emits an inline when it is referenced or dllexport.
  * A **vftable** (and with it the class's `??_E`) is emitted only by objects that need it: those
    defining a ctor, or having an inline member that stores the vftable (an implicit copy ctor).
  * A class whose ctors are all out of line and whose copy ctor is user-declared has its vftable
    and `??_E` emitted **only by the TU defining the ctors**. They come at the class definition,
    i.e. **at the start of that TU's own code**: Object.cpp opens with the `??_E` of sMaterial,
    sGeometry, sObject, sPointSpriteGeometry (0x1000c610–0x1000c860), and the runtime TU with
    those of sRuntimeInstance, sRefTarget, sController (0x10018110–0x10018260).
  * The same `??_E` shapes appear in the scratch link at the same place (`ltcgmatch.py --order`).
* **Functions inlined everywhere disappear** when not exported (`fa3_internal`, `Worker`). The
  scalar `operator delete` of Kernel exists nowhere.
* **ICF still runs** (link's default with /OPT:REF; [link710-icf.md](link710-icf.md)). A folded
  function takes the survivor's slot: in one experiment `EngFree` landed at the end of the
  image, in `Q5`'s place. In Kernel, EngAlloc / `operator new` / `operator new[]` share
  0x1000c5b0, and `~sVirtual` / `~sStdIDFinder` / `~sStdNameFinder` share 0x10001930.
* **Dynamic initializers** (`$E`) and their atexit thunks are emitted after the CRT
  (0x10047930–0x10047ae0), in object order. That order confirms Kernel's TU order: lights,
  Load, math, Object, OTLENG, runtime, TEXMGR (see kernel.md).

## 3. Data

* Read-only data of a single object stays in per-object blocks, in object order (Kernel .rdata:
  Load 0x10056114, Object 0x10056190–0x1005628f, OTLENG 0x10056290–, runtime
  0x1005681c–0x100568c7, TEXMGR 0x100568c8–, tga 0x100569a4).
* Vftables emitted by several objects (COMDAT) form one block before those
  (0x10055b34–0x10056113); their internal order is not modelled yet.
* The LTCG map names functions with their original object (`f`, and `i` for inline) but omits
  many static data symbols. ltcgmatch treats an offset into a named .data/.bss neighbour as an
  unnamed static.

## 4. The matcher: `re/tools/ltcgmatch.py`

```
python re/tools/ltcgmatch.py Kernel.cpp Runtime.cpp Object.cpp Math.cpp [--report-only Runtime.cpp] [--show] [--order] [--keep]
```
(run from the project directory, or give full paths). It:
1. compiles every TU with its `build.json` (`flags`) plus `ltcg_flags` (default `/GL`), the same
   cl call as sh3match (junction path, `.\X.cpp`, so `__FILE__` is exact);
2. links them `/DLL /LTCG /OPT:REF /NOENTRY /MAP` with the VC7.1 CRT and PSDK libraries, in the
   order given; every unresolved symbol gets a definition in a generated plain-COFF stub object
   (never inlined), and the link is repeated;
3. binds each `// FUNCTION|STUB: KERNEL 0x...` annotation to a function of that TU's object:
   * first choice: the symbol defined in the next lines, or named by a `Class::Member` hint after
     the address (used for header-inline / compiler-generated members);
   * otherwise: best byte similarity;
4. verifies each bound function:
   * bytes outside relocated fields (DIR32 from the scratch `.reloc`, rel32 of
     call/jmp/jcc leaving the function);
   * every target, resolved through the map: functions bound in this run, imports, exports of
     the original, MATCHes of other Kernel reports. Unknown targets are inferred, seeded only
     from byte-exact functions. Read-only data contents must match (strings, `__real@`
     constants), and vftable slots are compared slot by slot;
   * jump tables, and the end of the function.

Reports go to `re/progress/kernel/<tu>.ltcg.json`; sh3match's `<tu>.json` is not touched.
`sh3match.py` has a `kernel` image entry for the fast non-LTCG path. It is accurate only for
functions without cross-TU inlining (Runtime.cpp: 27 of 38 there, against 36 with ltcgmatch).

Practical rules:
* Link all TUs that donate inlined code: Kernel.cpp (EngFree), Object.cpp (EngAlloc), Math.cpp
  (Random32). List **Kernel.cpp first**, because the first object emits the header inlines.
* A TU absent from the run is stubbed: calls into it stay calls. If the original inlined them,
  the caller cannot match until that TU exists.

## 5. Mixing /GL objects with non-/GL objects (relink experiments, 2026-10-28)

Measured with small scratch links and with the Kernel.dll relink (`layouts/kernel.py`,
kernel.md "Whole-file relink").

* **Code: all LTCG-generated code comes first in `.text`**, in /GL object order, before every
  non-/GL object and library member, *whatever the command-line order*. A plain COFF object
  listed before or between /GL objects still lands after all of them. So a blob cannot stand
  in for an unwritten object by command-line position.
* **Data: the opposite.** The LTCG module's `.rdata`/`.data`/`.bss` come *after* the data of
  every non-/GL object and library member loaded in pass 1, and before members loaded after
  code generation. Kernel.dll shows exactly this: D3DX's and the pass-1 CRT members' data first,
  then the game's, then secchk/seccook (pulled only by the generated /GS code).
* Members referenced only by /GL code are still pulled in pass 1: a /GL object's symbol table
  lists its external references. Members pulled after code generation are those only the
  generated code needs: `__ftol2`, `__security_cookie`, `@__security_check_cookie@4`,
  `__fltused`, and the like.
* Dynamic initializers go to `.text$yc` (atexit thunks to `.text$yd`), after all `.text`. Their
  `$E` names are static symbols.
* **`/ORDER` works on LTCG functions.** Packaged LTCG functions can be interleaved with non-/GL
  COMDATs by name. Two limits:
  * functions LTCG keeps static (`?InitSinTable@@YAHXZ`, `?AddVisibleSector@@...`, `$E..`)
    cannot be ordered (LNK4037) and land after every ordered unit;
  * unordered COMDATs follow all ordered ones.
  Undecorated names in the order file get a `_` prefix from link, like on the command line.
* **COMDAT selection between a blob and a /GL object.** A non-/GL COMDAT with selection ANY
  loses to the /GL object's copy even when it comes first on the command line. With selection
  LARGEST the larger one wins. A blob's padded function is usually the larger one, but the
  /GL copy wins when the compiled function is longer.
* **ICF folds identical blob COMDATs.** Filler or marker COMDATs with the same bytes are folded
  into one, so each must have distinct contents.
* **A compiled non-first TU duplicates the first object's header inlines.** Every dllexport
  class a TU sees gets its implicit members and in-class inlines generated (the "header
  group"). In the original they were COMDAT-folded into the first object's copies. With the
  first object as a blob, link keeps the compiled copies whenever selection cannot pick the
  blob's: the blob's copy is renamed or the compiled one is larger. The compiled TU's code then
  grows by the size of its header group: about 0x780 bytes for UserInput.cpp, 0x6e0 for
  Lights.cpp, 0x920 for Math.cpp. Its extra dllexport members also add exports.
  **Mixing therefore works best with the first object (Kernel.cpp) compiled.**

* **A blob reference removes an LTCG custom convention.** When a non-/GL piece references a
  function by name, LTCG must keep the standard convention. In the Kernel relink, blob TUs
  call `operator delete[]` (0x10001060, esi convention in the original), so the compiled
  delete[] gets cdecl, becomes byte-identical to EngFree and is ICF-folded into it; every
  compiled `??_E` then pushes the pointer and calls EngFree (+0x10 bytes each). This is a
  mixing artifact; with every caller compiled it goes away.
* **ICF survivors differ in the mixed link.** Identical COMDATs of two compiled objects
  (`??_E sBind` in Runtime, `??_G cEngAnswer::sCloneRequest` in Load; `cAnswer::CheckVersion`
  and the lights' `Affect`) fold to the other survivor than in the original, moving 0x70
  bytes from Load to Runtime. Layout tools must not take an ICF alias as a TU's first
  function.

## Notes from CreateStrips / ConnectFaces (2026-10-28)

* LTCG drops a register parameter quickly: a standalone /GL link of ConnectFaces passes `g`
  in eax (as the original) only while the body is the bare edge search; adding any one
  conditional (a float test, or `if (a == 7) return;`) puts all five arguments on the stack.
  Static or global linkage, a helper (inline or not) for the float tests, parameter order and
  local declaration order made no difference. Plain cl's static-function convention behaves
  the same. The original keeps `g` in eax with the full body, so its source differs in a way
  not found yet.
* cl 13.10 fully unrolls a constant 3-iteration loop without an inner loop
  (`for (k = 0; k < 3; k++) { v = f[k]; if (cnt[v] < 15) ... }`); loops with an inner loop
  stay rolled. The original CreateStrips shows the unrolled form.
* A **static** function that LTCG does not inline cannot be placed by /ORDER (LNK4037) and
  lands after the last ordered unit; give helpers global linkage in TUs that are relinked
  with an order file. LTCG gives both the same code.

## Open items

* ~~`??_E` of the first object~~ (solved): every `??_E` in Kernel calls `EngFree` on the scalar
  path and the out-of-line `operator delete[]` (0x10001060, esi) on the vector path. Two causes:
  1. LTCG inlines `EngFree` into the inline scalar `operator delete` first (bottom-up), and the
     grown delete is then no longer inlined into the `??_E`. `#pragma inline_depth(0)` around the
     inline `operator delete` keeps its body a plain call, so it is inlined as `call EngFree`.
  2. cl 13.10 calls `operator delete[]` from a vector deleting dtor only when a declaration of
     it is in scope; otherwise the vector path calls the scalar delete too. Kernel.h's DLL view
     declares `void operator delete[](void *)`.
  The first object also defines EngFree and delete[] *before* including the class header
  (0x10001000/0x10001060 precede the header inlines at 0x100010b0).
* ~~Implicit `operator=` calling a large base `operator=`~~ (solved for sController):
  * Plain cl (sh3match, no /GL) already calls `sController::operator=` out of line. Only our
    LTCG inlines it afterwards.
  * A user-declared `__declspec(noinline)` memberwise `operator=` in the DLL view reproduces
    the original for every derived controller. It keeps the same decorated name, and its own
    bases are still inlined at compile time.
  * A global inline_depth of 4, 5 or 6 was worse; 8 stays the best value.
* **Our LTCG inlines direct cross-TU calls more readily than the original's.** It inlines in
  both directions, so this is a difference in budget or heuristics, not a single switch.
  Cases:
  * EngFree at explicit call sites (CreateTexture). The original calls EngFree there but
    inlines it at `delete` sites, even within one function (~sGeometry).
  * VectorialProduct (ComputeFaceNormal). The original does inline it into
    sCamera::SetParameters.
  * sController::operator=.
  * Transform3D::Init: the original inlines it in CreateClones and sObject::Load; ours calls
    it.

  Ruled out for EngFree:
  * `/Ob1`: matches collapse globally (320 -> about 230).
  * a `noinline` EngFree plus a full-body inline `operator delete`: the out-of-line delete
    copy gets an LTCG convention and does not fold into EngFree, so every `??_E` breaks.
* `#pragma inline_depth(0)` around a function also stops LTCG's cross-module inlining into it
  (operator new stayed a call). The pragma state is recorded per function in the IL.
* Adding a TU to the link, or removing one, changes LTCG inlining elsewhere: Kernel.cpp went
  from 134 to 139 matches when Load.cpp joined the run. Compare counts only between runs with
  the same TU list.
* A static data symbol whose address is inferred can conflict between functions after data
  moves (Math ToRadAngles, Runtime sHashTable::Find: 100% bytes, 1 reloc error). Such a
  conflict is a matcher artifact, not a code difference.
* A dllexport class's implicit members are generated in every TU that sees the class, at the
  class definition: that is how the header groups show which classes each object saw (kernel.md,
  TUs 1-4).
* `ltcgmatch.py` map parsing: `MAPLINE` is case-insensitive and its optional `i` flag swallows
  the first letter of an object name starting with `i`/`I` (`Input.obj` -> `nput.obj`), so a TU
  named `I*.cpp` binds nothing but its COMDATs. Kernel's sInput TU is `UserInput.cpp` for that
  reason.
* Model of the COMDAT vftable block order in .rdata; ICF survivors under LTCG (the
  linkicf.py model should apply to the LTCG output object; not yet checked).

## 6. Findings from the D3D TUs (OTLENG_dx, TEXMGR_dx, tga, lights; 2026-10-28)

* **A class-level dllexport blocks LTCG conventions for its ctor.** Exported functions are never
  re-conventioned, and `struct KERNEL_API X` exports the ctor too. sTexture's ctor (0x10019610,
  `this` in ecx, TexType in eax) and Load (edi) need the DLL view to put KERNEL_API on the
  exported members only.
* **`delete[] p` reproduces an inlined EngFree at a free site.** LTCG inlines the out-of-line
  `operator delete[]` together with its inlined EngFree; plain `delete` and explicit `EngFree()`
  stay calls (fixed sVertexProgram/sPixelShader::Unload). Worth trying on the EngFree DIFFs of
  Object.cpp and Load.cpp.
* **Exported functions are inlined too.** Our LTCG inlined the exported
  sTextureManager::GetTexture into cEngAnswer::CreateTexture, the original calls it.
  `__declspec(noinline)` on the definition reproduces the call (as for VectorialProduct).
* **Callers decide what exists.** A function whose only callers are in a TU missing from the run
  is dropped by /OPT:REF, and its annotation binds to some other function (InitRenderStates bound
  to `??_EsDrawList`). A STUB caller that passes constants lets LTCG fold the whole callee chain
  away (the lights' ActivateLight/UpdateLightColor/TouchLight vanish while sCamera::LowRender is a
  stub calling `ActivateLight(0, false, ...)`).
* **Static functions are in the map** (e.g. OTLENG's BeginPrimitives binds and matches); they keep
  their register conventions (esi, ebx, eax ...).
* **Some register parameters are not reproducible from the declaration.** OptimizeIndices
  (0x10015ac0) receives nVerts in eax in the original; static, global, every parameter order,
  `inline`/`noinline` and an unsigned type all failed. It seems to follow the caller's register
  allocation.
* **Cached bool render states** compare as bytes: `if (cache != (unsigned char)on)` gives
  `cmp byte [cache], al` as in the original (a `bool` compare adds `test/setne`). A BOOL argument
  computed as `on ? TRUE : FALSE` gives the original's `setne` (EnableDepthTest).
* **Store/vtable-load ties** (`mov ecx,[dev]; mov [cache],eax; mov edx,[ecx]` versus ours with the
  store after the vtable load) did not move with statement order, an assignment inside the
  argument, or an inline SetRenderState wrapper (EnableSpecular, SetStencilMask).
* **Data placement:** some .data/.rdata used by TEXMGR (0x100686b0-0x100686c0, 0x10056488-
  0x10056780) sits before the runtime TU's block, i.e. in OTLENG's position by object order.

## Note: `#pragma inline_depth()` without an argument
In cl 13.10 a bare `#pragma inline_depth()` does **not** restore the /O2 default. Inlining stays
off for the rest of the translation unit, so small static inlines become calls. Kernel.h's
DLL-view `operator delete` uses `inline_depth(0)` and must be followed by an explicit
`#pragma inline_depth(8)`. 8 measured best across Kernel.cpp, Runtime.cpp, Object.cpp and Math.cpp:
it gives 130 matches against 129 with 255.


## Findings, 2026-11-02 (Load/Object pass)

* **Unroll suppression.**
  * cl 13.10 does not fully unroll a small constant loop in a function that contains an inlined
    callee whose branch on a constant argument was folded. Compile-time and LTCG inlining
    behave the same.
  * Examples:
    * CreateClones stays rolled only through the inlined `ChangeParent(parent, true)`.
    * Rotate's inlined `Init(true,false)` is rolled.
    * A hand-written identity loop with no such branch always unrolls.
  * sObject::Load reproduces the original's rolled identity loop through
    `__forceinline InitTransform(local, true, false)` (KernelImpl_Load.h).
* **Whole-link inlining budget.**
  * Our LTCG keeps `local.Init(true,false)` out of line in sObject::Load because of a budget that
    depends on the whole link. Small subsets (Load+Math, Load+Object+Math, ...) do inline it.
  * The original's budget differed, so forced inlines stand in where the original inlined.
  * (2026-11-05) The threshold is on the link's total live IL, weighted by function size. Every
    live function counts, including helpers that are inlined everywhere; data and unreferenced
    functions do not. Kernel's tree sat exactly on it. Removing decomp helpers (duplicate static
    copies, private copies of Math functions) restores room. Measure it with tiny exported probe
    functions (kernel.md, "Session 2026-11-05 (LTCG inline budget)"). c2's own knobs are
    `link /d2:-inlT<n>` / `-inlS<n>`, for diagnosis only.
* **EngAlloc.** EngAlloc written as `void *p = 0; if (size) allocsize += _msize(p = malloc(size));
  return p;` makes every LTCG-inlined copy cache `_msize` in a register, as the original does
  (CreateKeys and sGeometry::Load).
* **ConnectFaces' register parameter.** A conditional outside the found-loop keeps `g` in eax.
  Any load-based conditional inside the k loop drops it.
