# Decisions needed for the functional DLL rebuild

Each question has a recommendation. Background: [KERNEL_ASSESSMENT.md](KERNEL_ASSESSMENT.md),
[DLL_OVERVIEW.md](DLL_OVERVIEW.md).

## Answers (user decisions, 2026-11-20; binding for the DLL rebuild)

* **Goal.** Kernel.dll, then the other DLLs, built from source alone and **functionally** identical to the
  original (exports, behaviour, data formats, interfaces / vtables), not byte-identical. Toolchain stays
  cl 13.10.3077 / link 7.10, LTCG on as in the original (Q3: on).
* **Q1: yes.** A DIFF function that is functionally reviewed and, where feasible, emulation-tested counts
  as done, with the new status **FUNC-EQ** (recorded in `re/archive/tools/data/func_eq/<image>.json`, reported by
  `progress.py` separately from MATCH).
* **Q2: yes.** The build links the SDK's `d3dx9.lib` (the original's own library). The later toolchain
  question stays open.
* **Q4: (b), free layout.** No address-preserving `/ORDER` for Kernel. Accepted consequence: GWX's patched
  SH3Collisions recognises a return address in Kernel's `sObject::Action` (0x1000e8a0), which no longer
  matches, so that GWX collision-damage fix silently stops working with GWX's plugins. **This fix must be
  re-verified once our own SH3Collisions is native** (notes in KERNEL_ASSESSMENT.md, DLL_OVERVIEW.md,
  community-patches/PLAN.md and STATUS.md).
  **Updated 2026-11-21 (user-approved TEMPORARY fix, applied):** the layout stays free, with one TEMPORARY
  (GWX-DLL compatibility) device: `build_kernel.py` puts a small int3 filler first in .text (`/ORDER`;
  0xd0 bytes in build `kernel_msaa2`) so that sObject::Action sits at an address ending in 0xe7e0 and its
  child-call return address ends in 0xe8a0, as GWX's SH3Collisions expects (`--no-gwx-collision` turns it
  off; `check_gwx_collision.py` asserts it on every build). The exe side needed a fix too: the second tested
  slot is a stale one, so our CP/MOD exe must enter SH3ColManager::Action at the original's stack depth
  (`CPGwxSceneAction.cpp`, `build_cp.py` KEPT_SITES `jmp back`). With both, the two slots hold what they hold
  in GWX (KERNEL_ASSESSMENT.md section 12). Remove both devices when our own SH3Collisions applies
  `CollisionDamageFactor` in ColisionableObject::HitDamage.
* **Q5: yes.** Differential emulation of single ORIGINAL functions (unicorn, from a copy of the original
  DLL; never the game or a whole binary) is allowed for equivalence tests: `re/tools/emucheck.py`.
* **Q6: yes.** Byte-identity-only steps (POST, Rich header, phantoms, hint values, IAT order) are not used
  for functional builds; the hybrid relink and its test stay as the byte-level record.
* **Q7: keep.** Original game bugs are reproduced and documented, not fixed; fixes come later, switchable.
* **Q8: yes.** Done 2026-11-20 (package K0): the stale reports were deleted, `progress.py` skips reports
  whose TU no longer exists and counts an LTCG TU by its `.ltcg.json` only; PROJECT_STATUS.md corrected.
* **Q10: (b) / (c).** Sound.act: the public sources of the matching libogg / libvorbis version (BSD);
  Multiplayer.act: the ubi.com online part becomes a graceful stub that keeps LAN play. (Not package K0.)
* **Q11: yes.** `re/tools/build_kernel.py` keeps the image-specific part in a recipe (`RECIPES`), reusable
  for SH3Sim.act.
* Q9 (who tests in game) is unchanged: agents build, the user tests on a copy of the game folder.

**Q1. Does a DIFF function that is functionally reviewed count as done?**
Proposal: yes, with a new status (for example `FUNC-EQ`) recorded per function with its evidence (the
fingerprint comparison plus a written side-by-side verdict, as for the 25 sh3.exe functions in
FITTED_AND_UNMATCHED.md section B). MATCH stays the stronger proof and is still preferred when a review
finds a cheap natural fix. Kernel then needs 73 reviews, not 73 matches.

**Q2. D3DX: may the build link the SDK's `d3dx9.lib`?**
The original's static D3DX *is* the DirectX 9.0a `d3dx9.lib` at `E:\tools\dxsdk_2003` (identified member by
member), so for this phase linking it is functionally identical by construction. Recommendation: yes. For
the later toolchain change it needs a decision: (a) keep linking this old static library (VC7.0-era COFF;
newer linkers usually accept it, but it imports msvcr71-era CRT entry points such as `_CIpow`); (b) switch
to the redistributable `d3dx9_NN.dll` (a different D3DX version: the shader assembler and texture filter
are not bit-identical); (c) replace the four calls the game makes (D3DXAssembleShader,
D3DXLoadSurfaceFromMemory, D3DXFilterTexture, D3DXMatrixMultiply) with own code. Recommendation for later:
(a) while possible, then (c).

**Q3. LTCG on or off?**
Recommendation: on (`/GL` + `/LTCG`) for this phase, as the original. Every MATCH proof is a proof of the
LTCG output; turning LTCG off changes the code of almost every function and would turn proven MATCHes into
unreviewed code. For the later toolchain change the question comes back (and then applies to every function
anyway).

**Q4. Keep Kernel's code at its original addresses?**
Nothing loads Kernel at a fixed address and every import is by name, so placement is not needed for
function. One exception: GWX's patched SH3Collisions.act recognises a call path by the low 16 bits of a
return address inside Kernel's `sObject::Action` (0x...e8a0) and by fixed stack depths. Without the original
placement that GWX fix silently stops working while GWX's plugins are in use (no crash). Options: (a) an
/ORDER layout that keeps the addresses (one extra session; 4 longer DIFF functions to fix or move); (b)
accept it, because the native plan moves the collision-damage fix into our own SH3Collisions.
Recommendation: (b), with (a) only if the rebuilt Kernel must be used with GWX's patched plugins before
the native SH3Collisions exists.
Decision (2026-11-20): (b). Updated 2026-11-21: a TEMPORARY fix is applied, which is smaller than (a): only
the low 16 bits of sObject::Action's address are restored, with a filler, and the exe enters the
collision manager at the original's depth (see the summary above and KERNEL_ASSESSMENT.md section 12).

**Q5. May single original functions be executed in an emulator for differential tests?**
Loading the original Kernel.dll in a test process would run an original game binary, which the project
rules exclude. Emulating one original function's bytes (unicorn, installed) on synthetic memory, with no
OS and no game, would turn most DIFF verdicts from "reviewed" into "tested" (math, controllers, geometry,
TGA reading). It still executes original code, so it needs an explicit yes. Recommendation: allow it for
the pure functions of the DIFF list, read-only copies only.

**Q6. Drop the byte-identity-only steps in the functional build?**
TimeDateStamp, the Rich header, import hint values, the phantom-import and .reloc ballast devices, and the
IAT order exist only for byte identity. Recommendation: leave them out of `build_kernel.py`; the hybrid
relink and its test stay as the byte-level record.

**Q7. Original-game bugs: keep or fix?**
"Functionally identical" means keeping them. Recommendation: keep them in the default build; any fix goes
behind a switch (as the community patches do), so the default stays the original behaviour. None were found
in the Kernel audit so far.

**Q8. Stale progress reports and the published counts.**
`progress.py` double-counts Kernel (plain and LTCG reports of the same TU, and a stale
`OTLENG_dx_a.ltcg.json`), StateMachine (`_v_u2.json`) and FileManager (`IniFile_hi.json`), so
PROJECT_STATUS.md shows Kernel 1,009 / 754 instead of 569 / 496. May an agent delete the stale reports
(they are git-ignored), make `progress.py` prefer `.ltcg.json` over the plain report of the same TU, and
correct PROJECT_STATUS.md? Recommendation: yes.

**Q9. Where do functional builds go, and who tests in game?**
Proposal: `build_kernel.py OUT` writes into a build directory; the user copies the DLL into a copy of the
game folder and plays (as for the from-source sh3.exe). Agents never run the game. Is a checklist of
what to exercise (rendering, textures, lights, cameras, loading, save/load) wanted with each DLL?

**Q10. Third-party code with no source for this toolchain.**
Sound.act's Ogg Vorbis / libogg / EAX code (built with VC6) and Multiplayer.act's ubi.com SDK. Options:
(a) keep them as binary objects extracted from the user's own files at build time (not "from source alone",
nothing of it in the repository); (b) Sound: compile the matching public libvorbis/libogg release with the
current toolchain (functionally identical if the version matches; to be identified); EAX: to be checked whether
that code is only glue to DirectSound property sets / `EaxMan.dll` (then it can be rewritten); (c) Multiplayer: stub the ubi.com online part, keep LAN if it
does not depend on the SDK. Recommendation: (b) for Sound; for Multiplayer decide whether it is in scope
at all.

**Q11. One LTCG build tool for Kernel and SH3Sim?**
Both images are /LTCG. Recommendation: write `build_kernel.py` so that the image-specific part is a
recipe (TU list, libraries, checks), and reuse it as `build_ltcg_dll.py` for SH3Sim.
