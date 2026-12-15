### Kernel.dll: WEAK records, added runs and reviews (eosB fork D)

Scope: Kernel.dll's 71 FUNC-EQ records. Coverage comes from kread/reverify.sh re-run on b2 (K1 k1emu, K2 k2emu
cases.py, K3 k3emu evidence.py, K5 test_texmgr_emu, kbool runs.sh). K4 is added through `eosB/k4cases.sh`, a copy
of k4emu/cases.sh without `python -I`: `-I` ignores PYTHONPATH, so no edge recorder loaded in K4's runs. Then the
runs added here.

**Counting fix (cov.py):** the listing of a function now stops at its first switch table (`jmp [r*4 + T]` /
`movzx r, byte [r + T]` with T inside the extent). cl places the tables after the code, and decoding them as
instructions gave phantom jccs: 11 of cEngAnswer::Answer's "200", and some at the ends of ReadSurface,
WriteSurface and gliReadTGA. Kernel's total is now 1,234 real jccs (was 1,252).

**Before / after (the original's jccs, K1-K5 + K4 logs -> + eosB runs):** both ways 788 -> 821, one way 229 -> 270,
never 217 -> 143. Answer moved jccs from "never" to "one way": it is emulated for the first time. WEAK records
26 -> 22. **No run gave a difference, and no real difference was found.**

**Added runs** (`re/archive/experiments/eosB/runs_D.txt`, `runs_D2.txt`, `runs_D3.txt` through `extra.py`; edges in
`build\eosB\cov\extra_kernel.jsonl`; both precisions each, --fpx, memory reads compared):

| record | added | both / one / never, before -> after |
|---|---|---|
| cEngAnswer::Answer 100078a0 (K2: review only) | messages 0..13 x sub 0..12 with a generated `this` and data; messages 6 / 7 with GlobalFind returning NULL / an object; message 10 with GetRuntimeClass returning a class of each id of the two creation switches (0..7, 0x3e8..0x3ee, 0x3f3, 0x3f4); messages 10 / 11 with FindBypID found / not found. 37 runs x 2 precisions: 66 PASS, 0 DIFFERENT; 8 TIMEOUT (GlobalFind returning an object for messages 6 / 7, and two class ids: walks of generated object lists, no verdict; a first message-6 run on generated lists timed out too and was replaced by the GlobalFind runs) | 0/0/189 -> 27/47/115 |
| SetTriangle 1000bd60 | normals with y = 1.0f exactly (the original tests the bits against 0x3f800000 and skips the divide), all / some | 0/3/0 -> 3/0/0 |
| sTextureManager ctor 10001f70 | malloc returning NULL | 1/1/0 -> 2/0/0 |
| sLight ctor 10006590 | sCamera::MaxColor = 2.0 (it starts as 1.0, so the ColorToVector clamp flag had one value) | 0/1/0 -> 1/0/0 |
| FirstSupported 1001afc0 | an empty format list (count 0) and a 2-entry list | 2/1/0 -> 3/0/0 |

**Reviewed per site, not run.** `untaken.py` (new) aligns both functions' normalised instruction streams
(registers -> R, stack offsets -> [esp+N], image addresses -> ADDR; difflib). For every original jcc not taken
both ways, it compares the block of the direction the evidence did not run with the same block of ours, up to
the next control transfer. `jccsbs.py` (fork A) checks that each such jcc has the same test on both sides.
Per record (`build\eosB\forkD\unt\*.txt`, `sbs\*.txt`):

| record | instructions in equal runs | untaken blocks identical / differ / unpaired | the differing ones, read by hand |
|---|---|---|---|
| LowRender 10012c90 | 731 / 742 | 43 / 0 / 0 | - |
| CreateDrawList 10015e50 | 770 / 804 | 30 / 5 / 0 | register / stack-slot choice, store order |
| CreateStrips 1000dac0 | 776 / 794 | 27 / 1 / 0 | the original preloads the EngFree / _msize import pointers into esi / edi before the NULL test; same calls |
| OptimizeIndices 10015ac0 | 269 / 290 | 17 / 6 / 0 | register choice and the order of the cache-model counter resets; LTCG's nVerts convention (K4) |
| sGeometry::Load 10009d60 | 419 / 419 | 20 / 0 / 0 | - (the one-way tests are the empty-array counts K2's chunks never give) |
| WriteText 10010020 | 275 / 313 | 11 / 7 / 0 | the unsigned-to-float fix-ups of the colour bytes (`and 0xff` first, so the `jge` is always taken and the fix-up dead) and the font-texture branch: the same operations in another order |
| ComputeMeshNormals 1000c050 | 391 / 414 | 12 / 1 / 0 | the epilogue (frame 0x54 vs 0x40) |
| RenderStripList 100139d0 | 434 / 458 | 10 / 0 / 0 | - |
| gliReadTGA 1001bf50 | 300 / 364 | 4 / 1 / 5 | the 15 / 16-bit pixel-depth branch layout (ours folds the cmp 0xf into its loop) and the extent's table bytes |
| RayIntersect 1000d4e0 | 262 / 310 | 3 / 3 / 1 | epilogues: the hit index -1 is returned from edx in the original and from the stack slot set to -1 in ours (same value); the shared `return 0` tail |
| InitRenderStates 100177f0 | 539 / 560 | 7 / 0 / 0 | - (device caps / stage-count branches) |
| SetParameters 1000f7d0 | 206 / 280 | 0 / 4 / 1 | the same x87 products on the same operands in another order, store order |
| DeleteDrawList 10016820 | 93 / 103 | 5 / 2 / 0 | the loop counter in a register vs a stack slot; epilogue |
| ReadSurface 1001aba0 | 296 / 330 | 4 / 0 / 8 | the 8 "unpaired" are the original's pixel-format switch table after the last return (table bytes, no real jcc) |
| cAnswer::Poll 10047000 | 200 / 203 | 4 / 0 / 0 | - |
| sTexture ctor 10019610 | 116 / 120 | 3 / 0 / 0 | - |
| UploadSurface 1001b4c0 | 168 / 182 | 2 / 1 / 0 | an imul of the same operands scheduled earlier |
| PointInsideExtendedTriangleQuad 1000b200 | 125 / 143 | 2 / 0 / 0 | - |
| RecCloneSubHierarchy 1000eba0 | 30 / 34 (ours) | 1 / 0 / 1 | the original inlines ChangeParent(child, this, false), ours calls it (its own record); the one-way jccs are that inline copy's `parent != NULL` test with parent = this (never NULL) and the loop end |
| LineTo3D 10015230 | 83 / 83 | 2 / 0 / 0 | - |
| GetPixels 1001a720 | 56 / 57 | 2 / 0 / 0 | - (the NULL tests of the optional format / type out-pointers) |
| cEngAnswer::Answer 100078a0 (after the runs) | 2,162 / 2,276 | 268 / 8 / 23 | K2 section 2.3's shared creation tail (the original jumps into one tail, ours has its own copy; the `eax = [esi]` load and the `0, 0, ptr` pushes before the jump vs at the tail, same values), the sBind store order (+0x1c / +0x28) and the `inc` order; the 23 "unpaired" are the six jump tables after the code |

Kernel's GetPixels plain emucheck run (kread's 1001a720 --cases 40) faults or times out alike on both sides (0
returned). Its evidence is test_texmgr_emu (the coordinator agreed).

New tools: `untaken.py`, `k4cases.sh` (k4emu's cases.sh without -I), and the cov.py table cut.
