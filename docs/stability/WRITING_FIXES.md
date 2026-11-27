# Writing a stage-2 fix

How a fix is put into the reconstructed sources without changing the byte-identical reference build. Each rule
below has broken a build at least once. The per-entry work list is [STABILITY_FIXES.md](STABILITY_FIXES.md), the
status of every entry [FIX_STATUS.md](FIX_STATUS.md).

## The mechanism

`src/silenthunter_root/silenthunter3/src/Stability/Stability.h`. Every fix is gated by the master switch
(`communitypatches.ini [Stability] Enabled`, default 1) and compiled only into the changed builds (`STAB_ENABLED`,
plus `STAB_EXE` for sh3.exe TUs; set by build_cp.py and `--stability` of build_dll.py / build_kernel.py). Without
`STAB_ENABLED` the macros expand to the original tokens:

| Macro | Fixed build | Reference build |
|---|---|---|
| `STAB_RET(cond)` | `return;` when the fixes are on and `cond` holds | nothing |
| `STAB_RETV(cond, v)` | `return v;` likewise | nothing |
| `STAB_DO(stmt)` | `stmt` when the fixes are on | nothing |
| `STAB_ORIG(stmt)` | the original statement, only with the fixes off | `stmt;` |
| `STAB_SEL(fixed, orig)` | `fixed` or `orig` by the switch | `orig` (the bare original tokens) |

Helpers (fixed build only): `StabClamp`, `StabWrap`, `StabCopy`, `StabUnsafeRelPath`, `StabIEq`; in sh3.exe also
`StabFileSize` and `StabFileExists` (Stability.cpp, see rule 5). `Stability/StabFile.h`: write-then-replace
file helpers (`StabReplaceFile`, `StabCloseAndReplace`, the save-set commit) and the BMP row writer.
The DLLs ask sh3.exe for the switch (`SH3_StabilityEnabled` export); a vanilla exe has no such export, so the
fixes are off there.

## Rules

1. **No line added or removed** in an existing source file: many TUs pass `__LINE__` to the allocator. Put a fix
   on the line it belongs to; lines before a `#line` directive do not count.
2. **The include.** Replace a blank line near the top with `#include "../Stability/Stability.h"`, or put it
   before a `#line`. Even then the include shifts the compiler's `$L`/`$T` label numbers, which is harmless for
   a plain object (stabcc accepts it) but **not for an LTCG (/GL) object**: Kernel.dll's game TUs are /GL and
   the byte-level relink (`re/tests/test_relink_kernel.py`) sees the changed intermediate code. Kernel TUs
   therefore get Stability.h through `KernelImpl.h`, `KernelImpl_D3D.h` or `tga.h`, whose closing block includes
   it only under `STAB_ENABLED` and otherwise defines the no-op macros.
3. **No change to the original code's declarations**: no new members, no unions, no changed types, no new
   inline functions in headers, no reordering. A shared or precompiled header that gains IL (a union, an inline
   function) changes vanilla bytes through the PCH even where nothing uses it.
4. **No new static data in an sh3.exe TU** (its `.data`/`.bss`/`.rdata` must keep its size; function-local
   statics too). **No large static data in a DLL** either: the DLL checks compare the data sections, and a
   3.9 MB scratch table failed Kernel's; allocate it (`malloc` on first use) instead.
5. **No new import reference from an sh3.exe TU.** link meets the imports in object order, so a TU that calls
   an API it did not call before reorders sh3.exe's import table. Call it through Stability.cpp (linked last),
   as `StabFileSize` / `StabFileExists` do. A DLL may gain an import only if `re/tools/check_dll.py`
   (`STAB_NEW_IMPORTS`) allows it.
6. **Prefer the code already there.** An extra inline helper or a second call to a function the TU already has
   can make the linker's identical-COMDAT folding (ICF) keep a different copy of a folded function, which
   moves reference symbols. build_cp.py handles the fold placement (`icf_order_inserts`) and keeps
   function-local statics and associative data in place, but a fix that just uses the existing function
   (`GetGameObject` instead of a new `FindGameObjectC`) avoids the question.
7. **Macro gotchas.** `if (c) stmt; STAB_DO(...)` puts the macro outside the `if`: write
   `if (c) { stmt; STAB_DO(...) }`. `break`/`continue`/`return` inside `STAB_DO` act on the enclosing loop or
   function. Commas inside a `STAB_*` argument must sit inside parentheses. `STAB_SEL`'s two branches must have
   the same type, and `orig` must be the exact original expression.
8. **No undefined behaviour to save a member**: a fix that needs state the original object does not have waits
   for the VS2022 port (stage 3), where declarations may change (SIM-110 was reverted for this).
9. **Category A only**: the original behaviour stays in every case that does not fault. A fix that changes what
   a player sees in normal play is category B and gets its own default-off switch (GAMEPLAY_FIXES.md).

## Checks

* Per TU, before and after the edit: `python re\tools\stabcc.py --baseline FILE.cpp`, then
  `python re\tools\stabcc.py FILE.cpp`: the reference compile must be IDENTICAL (or identical except label
  numbers), the `STAB_ENABLED` compile must build, and an sh3.exe TU must not gain an `__imp_` reference.
  For a Kernel TU also run it with `STABCC_FLAGS=/GL` (the LTCG intermediate code; it must be IDENTICAL; from
  Git Bash set `MSYS2_ENV_CONV_EXCL=STABCC_FLAGS` so the flag is not turned into a path).
* `git diff --numstat`: equal added and removed counts per edited file.
* The full builds: `-Mode vanilla` (sh3.exe SHA-256 9914dace...), the default (GWX-compatible) and `-Native`
  (no reference symbol moved, import table identical, Kernel + DLL checks PASS); all with `-Tools E:\tools`.
* `python -m pytest re/tests -q -p no:cacheprovider` (the byte-level relinks: Kernel, SimData, ...) and the
  native tests under `src/tests` (FileManager also with `--stability`; `src/tests/Stability`).
