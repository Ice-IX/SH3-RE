# movietex.act: whole-file rebuild from source

`movietex.act` (15,872 bytes, 10 exports, Kernel plugin; `E:\SH3\vanilla\steam\movietex.act`,
identical to the GWX copy) is rebuilt from source with the recipe of
[missionengine.md](missionengine.md) / [property.md](property.md): compiled source plus libraries,
no original bytes. **The image differs from the original in 50 bytes, all inside
`movietex::Action`** (stack slot assignment and two `imul` operand orders, see *Residue*). Every
other byte is identical: headers, Rich header, sections, import directory and every IAT order
with hints, exports, `.rdata`, `.data`, `.reloc`, all other functions and the CRT.

* **Source:** `src/silenthunter_root/silenthunter3/src/movietex/`
  * `movietex.cpp` (`__FILE__` `.\movietex.cpp`), the only TU with code;
  * `movietex.h` (original name, `__FILE__` `e:\ubi_projects\...\src\movietex\movietex.h`; its
    inline Clone/CreateInstance bodies sit on the original EngAlloc lines 48, 57, 80, 92);
  * `bink.h`: a minimal RAD Bink declaration set (no Bink header existed in the tree);
  * `Placeholder.cpp` (the third C++ object of the Rich header), `build.json` (`"image": "movietex"`).
* **Function check:** `python re/tools/sh3match.py <...>/movietex/movietex.cpp`: **30/31 MATCH**
  (`// FUNCTION: MOVIETEX 0x...`; the compiler-generated and header-inline members and the four
  `$E` initializer/atexit stubs are annotated at the end of the file). Only Action differs (98%).
* **Ghidra export:** `re/analysis/movietex/` (from the Steam copy; identical to GWX). Ghidra
  misses most of Action's neighbours; `re/tools/mt_dis.py <lo> <hi>` disassembles linearly.
* **Rebuild:** `python re/tools/relink.py re/layouts/movietex.py` prints `50 differing bytes`.
* **Test:** `re/tests/test_relink_movietex.py`: link, residue (≤ 50 bytes, all inside
  0x10001c30-0x100028ac, no size delta), Rich header/PE offset, import directory with every IAT
  entry (address, hint, name), exports with addresses, section table. `test_byte_identical` is
  an expected failure.

## What the DLL contains

| class | role |
|---|---|
| `movietex : sController` (exported, 0x94) | plays an AVI (Video for Windows, AVIFIL32) or Bink (`.bik`) movie into texture slot `TexUnit` of the material it controls. `Action(0)` opens the file, creates the texture `<AVIFileName>` (or shares the texture of another movietex playing the same file); PRELOAD modes decode up to 60 frames to ARGB4444 and close the movie, NO_PRELOAD modes decode a frame per step. Alpha: constant, luminance, or luminance through a square-root table. |
| `movietexClass : CRuntimeProps` | runtime class "movietex" (category 1004, ID 0x13D4C399): 8 properties |
| `CAnimatedTexture : sRenderController` (0xA4) | runtime class "AnimatedTexture" (1001, ID 0xA72EC4BC): steps the texture transform over an XTiles x YTiles grid (`sCamera::EnableTexGen`) |
| `CAnimatedTextureClass : CRuntimeProps` | its property descriptor |

## Link

* Objects: `movietex.obj Placeholder.obj`.
* Libraries, in order: `Kernel.lib` (build/implib), PSDK 2003 `Vfw32.Lib` (its AVIFIL32 members are
  93/2179, the Rich header's extra 93/2179 x2), `binkw32.lib` (generated, below), `property.lib`
  (mkimplib from property.dll with movietex's hints), VC7.1 `msvcrt.lib`, `oldnames.lib`
  (`strcmpi` -> `_strcmpi`, the Rich header's 105/2067), `kernel32.lib`. This gives the import
  directory Kernel, AVIFIL32, binkw32, property, MSVCR71, KERNEL32.
* `/DLL /OPT:REF /BASE:0x10000000` (ICF by default); exports from `__declspec(dllexport)`.
* POST: the two link timestamps = 0x42AE99B9.
* **binkw32.lib** (`re/tools/mt_implib.py`): binkw32.dll exports decorated `__stdcall` names and
  movietex imports exactly those (`_BinkOpen@8`, IMPORT_OBJECT_NAME). The tool writes a def with
  `BinkOpen@8` (link makes the symbol `_BinkOpen@8`), patches every short import's name type to
  NAME and its hint to movietex's, and stamps the descriptor/null-thunk members 25/9466 (the
  Rich header's `25/9466 x2`, RAD's older import library).

## What had to be reproduced

| feature | how |
|---|---|
| props ctors call `[__imp_??0CCopyProp]` / `??0CAllocStrProp` uncached, then store a local vftable; their ??_G (end of object) call the imported dtors | property.h client view (BezierWaypoint agent) plus `__declspec(noinline)` in-class ctor bodies for CCopyProp and CAllocStrProp (codegen-recipes item 1). The inline bodies also put `??_GCCopyProp`, `??_GCAllocStrProp` first in the end phase, in that order. |
| `[__imp_?SetData@sTexture]` never cached in Action while two Bink imports are | Kernel.h: `sTexture::SetData` noinline in-class body for clients |
| `??4movietex` calls `[__imp_??4sController]` | Kernel.h: `sController::operator=` declared |
| function order: in place GetClassID, IsKindOf, op=, props ctor, GetRuntimeClass, ctors, anim GetRuntimeClass, anim props ctor, **props ??_G (0x10001710)**, anim ctor/virtuals; end phase ??_G CCopyProp/CAllocStrProp, Clone, CreateInstance, anim Clone/copy ctor/??_G/CreateInstance, **~movietex, Action**, ??_E | `operator delete` defined after the copy ctor (before the anim code), `operator delete[]` at the end of the file and used by ~movietex/Action (they become end-phase functions after the generated ones); `AnimatedTextureClass` defined *before* its ctor, so its implicit dtor already exists and its ??_G compiles in place right after the ctor (the movietexClass one is folded into it by ICF). |
| Kernel IAT order (EngAlloc after the props vftable thunks) | the movietex props ctor allocates with placement new on `EngAlloc(sizeof(T), __FILE__, __LINE__)` (same code), `operator new(size, file, line)`/`new[]` are defined after it. The BezierWaypoint agent found the more natural form, `KERNEL_API inline` operator new (Kernel exports it; clients never emit it); here it fixes the IAT too but changes the ICF survivors and lowers the `.reloc` VirtualSize by 4 (two dead DIR32 fixups fewer), and no placement of the other operators tried restores both. The original's exact operator set is therefore still open. |
| property IAT order (`??1CRuntimeProps` first) | `movietexRuntimeClass` defined before its ctor (implicit dtor compiled first) |
| ICF survivors (`movietex::GetClassID` at 0x1000, `CAnimatedTexture::GetClassID` 0x1790, the props ??_G at 0x1710) and `.reloc` VirtualSize | the dead COMDAT set: `operator new[](size, file, line)` defined (dead), no other operator new; checked with `re/tools/mt_icf.py` (linkicf model on the relink; `--drop/--add/--set/--search`) and the real link |
| .rdata: 2^23 after the CAnimatedTexture constants | `FtoB` declared early, defined at the end of the file (a static inline is compiled, and its constants created, at its definition) |
| Action's frame layout and code | locals at the top; the pixel copy read bytewise (`unsigned char *b = (unsigned char *)&l`) for the luminance; `if (m_fTime <= 0) do {...} while` ; switch cases in the order 2, 3, 0, 1; the `bih` aggregate initialiser; `Log2` reads the exponent byte through memory (keeps the store); the table init `(((i >> 4) << 8) + (i & 0xf)) << 4` |
| EngAlloc lines | movietex.cpp 23-30, 199, 219, 227, 354-361; movietex.h 48, 57, 80, 92 |

## Residue (50 bytes, Action only)

* **Stack slots**: the six 4-byte local slots are assigned to different variable groups
  (original: {i, Log2 temp, case-2 copy, x}, {bBink}, {pixel copy, constant alpha}, {f, FtoB temp},
  {mat, y}, {pStream}). Declaration order does not influence it; sharing one function-level
  pixel copy `l` was needed to get the original register choice in the alpha loops (and with it
  the original function size).
* **imul operand order** in `m_hBink->Height * m_hBink->Width` and in the frame offset: cl puts
  Width first here, Height in the original (in isolation cl puts Height first).
* Tools: `mt_cmp.py` (aligned instruction diff), `mt_try.py` (variants in a scratch tree copy:
  `--sub`, `--cmp`, `--order` with emission and external-symbol order).

## Header changes

* `Kernel/Kernel.h`: `sController::operator=` declared; client `sTexture::SetData` as a noinline
  in-class body. check_imports 477/477, 5/5; menubase's SetData user still MATCHes.
* `property/property.h` (client view only): noinline in-class ctor bodies for CCopyProp and
  CAllocStrProp. property.dll's relink is unchanged.
* `movietex/movietex.h`: real member names, the inline Clone/CreateInstance, the two runtime
  classes and CAnimatedTexture (under MOVIETEX_EXPORTS). sh3.exe's view is unchanged in layout.

## Open items

* Action's stack slot packing and the two imul orders (50 bytes).
* The original operator new/delete definitions (see the IAT row above).
* Diagnostics: `mt_diff.py` (sections, IAT per DLL, residue per function), `mt_place.py` (link
  map vs annotated addresses), `mt_iat.py` (pull order vs the original IAT inverted), `mt_icf.py`.

## gap2 annotations (2026-11-04)

`tools/gap2_unannot.py` finds no unannotated exact match.
