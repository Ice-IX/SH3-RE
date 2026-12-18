# Stage 3c work plan: the x86_64 build

Branch: **SH3-Modernization-x64** (created 2026-12-17 from SH3-Modernization at b9e1b19b). The stage plan is
STAGE3_PLAN.md section "3c: x86_64"; this document is the work order and the decisions taken for it.

## 1. Decisions (the user, 2026-12-17)

| # | Question | Decision |
|---|---|---|
| D1 | Saves between x86 and x64 | Start the port without the snapshot save system. x86 has used SSE2 since 3b, like x64, so the replay saves may already load across architectures: tested early (X6). The snapshot system (STAGE3_PLAN 3b) is built only if they diverge |
| D2 | `VoiceCommand.dll` (32-bit only) | Unavailable on x64, with one log line. It is off by default (`[SETTINGS] VoiceCommand`) |
| D3 | Mods that ship their own 32-bit `.act` / `.dll` | The x64 game skips them and logs each skipped file; the README says such mods need the x86 build |
| D4 | Multiplayer between x86 and x64 builds | Not a goal: same build only, as today |
| D5 | The menu movie on x86 | x86 keeps RAD's `binkw32.dll` |
| D6 | The menu movie on x64 without FFmpeg | A black menu background, one log line, a README hint to the download script |
| D7 | Getting FFmpeg | The user downloads it: a PowerShell script in `dist` (run by the user, never by the game) fetches the newest **9.x** `win64-lgpl-shared` build from BtbN (github.com/FFmpeg-Builds/FFmpeg-Builds), checks it against the SHA-256 GitHub publishes for the file, and copies only the DLLs the loader needs next to `sh3.exe`. We do not redistribute FFmpeg (no LGPL obligations now; if that changes: the exact source tarball as a release asset, the LGPL notice and texts) |
| D8 | Installing x64 | One architecture per game folder: the x64 package replaces the x86 files (`Kernel.dll`, the `.act` plugins etc. have the same names in both builds) |

Skipped by the user: an in-game V3 of C11/C12 before the port.

After the audit (X64_AUDIT.md, its open questions; the user, 2026-12-17):

| # | Question | Decision |
|---|---|---|
| D9 | `Message` / `CreateInstance` to pointer-sized types | One commit across all modules (a base and its overrides must change together); `uintptr_t` / `intptr_t` only, never `ULONG_PTR` / `DWORD_PTR` / `LONG_PTR` (they mangle differently on x86). Proof: x86 V1 codegen-only, exported names equal |
| D10 | `ENG_ASSERT_*` layout checks | The checks of in-memory structures become x86-only; save, network and mod structures keep architecture-neutral checks; the interfaces between our own modules (CPInterface.h etc.) are asserted per architecture |
| D11 | The menu page stand-ins (`SH3/MenuPages.h`) | Factory functions in the page files; the opaque x86-sized byte arrays go (x86: codegen-only) |
| D12 | x64 warnings | The pointer-truncation warnings (C4311, C4312, C4302, C4826) and C4263 / C4264 (an override that no longer overrides) are errors in the x64 configuration |
| D13 | Float-to-int of out-of-range values (`(int)3e9`: x86's ftol gives -1294967296, x64 0x80000000) | A shared helper that gives x86's result on both architectures |

## 2. The menu movie (Bink) on x64

- The only Bink file the game plays is `data\Movies\BackGrnd\Back1.bik` (movietex, the menu background): Steam
  "BIKi" 256x256 25 fps 1619 frames, GWX "BIKi" 256x256 25 fps 6968 frames, both without audio. The intro, logo and
  Naval Academy films are `.wmv` (Windows plays them; no x64 problem).
- An own decoder was not possible within the provenance rules: the public descriptions lack the tables and the
  coefficient coding (branch `x64/bink_decoder`, a75e3999, `docs/modernization/BINK_DECODER.md`). That branch has the
  reference: `src/tests/movietex/bink_ref.py` runs `binkw32.dll` in unicorn (never natively) and per-frame hashes
  of both files. Correction to its notes: RAD's buffer is R, G, B, A byte order (A = 0), bottom-up.
- **FFmpeg, loaded dynamically, user-supplied (D7).** The loader uses only long-stable functions (open, read
  packets, decode, convert) and that major version's DLL names (9.x: `avformat-63`, `avcodec-63`, `avutil-61`,
  `swscale-10`); a new major version is a deliberate step (rerun the comparison, bump the script and the loader).
  The colour conversion is FFmpeg's default (the user's choice (a), 2026-12-17): RGBA, rows flipped to RAD's order.
- **Comparison with RAD** (every frame, `binkw32.dll` under unicorn against FFmpeg's default conversion):

  | FFmpeg | File | Frames | Identical | Max difference per channel | Values off by > 2 |
  |---|---|---|---|---|---|
  | n8.1 (BtbN, lgpl-shared) | Steam | 1619 | 0 | 3 | 1 of 318 million |
  | n8.1 | GWX | 6968 | 4 | 9 | about 28,000 of 1.37 billion |
  | n9.1 (BtbN, lgpl-shared) | Steam / GWX | | | | the same histograms as n8.1, value for value |

  RAD's RGB is a pure function of FFmpeg's decoded Y/U/V at each pixel over all 8587 frames (no conflict), so the
  decoded images match; only the YUV-to-RGB conversion differs (RAD's blue is exactly `(4769*Y + 8192*U + k) >> 12`;
  red and green round in a way not fitted). BtbN's builds are LGPLv3 (they enable version 3).

## 3. Work order

| Step | What | Proof |
|---|---|---|
| X1 | **Audit, read-only in effect:** an x64 configuration of every project, compiled with the pointer-truncation warnings (C4311, C4312, C4302, C4244 on pointers, C4267) listed per module; inline asm, `_controlfp` precision calls, `long`/`size_t` in serialised structs, the layout table's x64 column (src/tests/layout/LAYOUT_TABLE.tsv), the third-party list. Output: a per-module list of sites | the list: **X64_AUDIT.md** + X64_AUDIT_SITES.tsv (done 2026-12-17, branch x64/audit) |
| X2 | **Build system:** the x64 platform in the generated projects and the toolchain check (today it refuses Platform ≠ Win32), output to its own folder, the x64 third-party libraries (libogg, libvorbis), `d3dx9.lib` x64, run_all with an x64 option. The x86 build stays unchanged | x86 images equal before/after |
| X3 | **Port, module by module** in dependency order (Kernel, MessageNet, FileManager, Utils, ... sh3.exe): the `Message(int, unsigned int, unsigned int)` interface to pointer-sized types (`uintptr_t` / `intptr_t` are `unsigned int` / `int` on x86, so x86 code and exported names do not change), pointer fields kept in ints, inline asm to intrinsics with the same rounding, `_controlfp` guards, serialised structs with fixed-width fields. The movietex FFmpeg loader (section 2), D2, D3 | x86: V1 codegen-only after every commit; x64 compiles; the layout tests on both |
| X4 | **Tests on x64:** run_all with an x64 column for the native suites (the emulator suites against the original stay x86); the function differential harness with an x64 column against our x86 (target: bit-identical) | suites |
| X5 | **First runs (the user):** start, menus, museum, new mission, combat, save and load own saves; crash dumps on x64 | user runs |
| X6 | **Cross-architecture (D1):** a V3 of x86 against x64 from the same new mission; then saves x86 to x64 and back | V3 + loads |
| X7 | **Shipping:** both builds in `dist`, the FFmpeg download script (D7), README / BUILDING / NOTICE, the skipped-DLL log (D3) | |

## 4. Known items (no decision needed)

- On x64 the DXT texture compression gives slightly different textures than on x86 (it depends on the x87 precision
  word; docs: the texture investigation in memory / LOAD_TIMES.md follow-up).
- D3DX: `d3dx9_43.dll` exists for x64; `Lib\x64\d3dx9.lib` is already extracted by `vs\setup\dxsdk_jun10.py`.
- libogg / libvorbis 1.3.x, dr_mp3 and the musl-based math library are proven identical on x86 and x64.
- The ubi.com GameService is our own source.
