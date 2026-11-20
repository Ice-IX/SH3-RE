# link.exe 7.10.3077: library search order and IAT order

Model: `tools/linkorder.py` (`predict(objects, libraries)`).
Test: `tests/test_linkorder.py`. It replays 20 randomized links through the real
link.exe and also checks hand-measured permutations. A further 240 random seeds
were run during development, including cases with up to about 50 IAT entries per
DLL, and every one matched.

## Summary

The IAT order is not the pull order. Two separate mechanisms are at work.

### 1. Library search (pull order): no surprises

* External symbols are kept in insertion order: the first time a symbol is seen.
  Command-line objects are read in order, and each object's symbol table is read
  in order. Members are added when they are loaded.
* The search runs in rounds. Each round visits the libraries in command-line
  order. For each library, link sweeps the still-undefined symbols in insertion
  order. When the library defines a symbol, link loads that member at once.
* The member's new undefined references are appended to the list, and the same
  sweep reaches them later. So static members inside one library chain in a
  single sweep. Symbols that belong to an earlier library wait for the next round.
* Rounds repeat until nothing is undefined or a round loads nothing.
* Loading a short-import member defines `__imp_X` and `X`. It references
  `__IMPORT_DESCRIPTOR_<dll>`. The descriptor member then references
  `__NULL_IMPORT_DESCRIPTOR` (once per image) and `\x7f<dll>_NULL_THUNK_DATA`.
  The descriptor is appended to the list when the first import of that DLL is
  loaded. As a result, the null thunk is pulled after every import of that DLL
  already in the list. In a mixed library such as msvcrt.lib, imports added by
  static members later in the same sweep come after the null thunk.
* `.text` holds the command-line objects first. Lib members follow in load
  order. An import thunk (`jmp [__imp_X]`) is emitted at the moment its member
  is loaded. With /opt:ref, thunks whose plain name is never referenced are
  dropped.
* The import-directory (`.idata$2`) and hint/name (`.idata$6`) orders are plain
  load order.

`/verbose` confirms this directly. Its `Found`/`Loaded` lines are exactly the
pull order. The earlier "rotations" (for example `[A..G] -> [B..G,A]`) are not
caused by the search.

### 2. IAT/INT order: an unstable qsort

The orders of `.idata$5` (IAT) and `.idata$4` (INT) are decided when sections
are laid out. The function at link.exe `0x41f450` copies a group's
contribution list into an array, in load order. The array holds every import
entry of every DLL plus each DLL's null thunk. The function then calls
`msvcr71!qsort` (call site `0x41f4a3`).

The comparator at `0x41f420` is `_mbscmp(con->mod->name, ...)`, where
`con+0x18` is the module and `mod+8` is the name. For import libraries this
name is the archive member name, which is the DLL name, for example
`KERNEL32.dll` or `Kernel.dll`. A debugger hook on the call site showed the
array before and after the sort, and both matched the model.

Because all entries of one DLL compare equal, the order within a DLL is
whatever the CRT quicksort happens to leave:

* partitions of 8 or fewer elements use a selection "shortsort";
* larger partitions use a median-of-three pivot, with skipping of elements
  equal to the pivot.

The null thunk still ends up last in its DLL's run. DLL runs are in
case-sensitive byte order, so `ADVAPI32 < DrawLib < ... < KERNEL32 < Kernel <
MSVCP71 < ... < WSOCK32 < movietex`. sh3.exe's IAT has exactly this order.

Consequences:

* With fewer than 8 entries plus the null thunk, a single DLL becomes
  `[e1..en-1, e0]`, a rotation. From 8 entries on, the order is the identity.
* The order inside a DLL depends on the whole image: on how many entries every
  DLL has and on the order in which all imports were pulled. It does not
  depend on symbol names within the DLL.
* In a big image, late-pulled entries can land anywhere, including slot 0. A
  quicksort swap pairs elements from both ends of a partition. This produces
  the reversed and forward runs seen in sh3.exe.

## Evidence

| experiment | result |
|---|---|
| one DLL, n = 1..40 refs | rotation for n <= 7, identity for n >= 8: shortsort/quicksort cutoff on n+1 elements |
| 2 DLLs, all (m,n) in 1..4 x 1..8, both lib orders; 3-DLL cases | all 86 cases reproduced by qsort(key = DLL name) |
| task's kernel32/user32/advapi32 measurements | all four reproduced (e.g. [user32,kernel32] gives KERNEL32 = [Sleep, Exit, Close, Tick, LastErr]) |
| map file | `.idata$5` grouped by DLL name order, not load order; `.idata$2`/`.idata$6` in load order |
| debugger on `0x41f4a3` | qsort called twice (`$4`, `$5`) on n = total entries + null thunks, element = contribution pointer |
| `/verbose` with static libs | sweep order = insertion order; appended references are visited in the same sweep; rounds restart at lib 1 |
| 20 test seeds + 240 extra random seeds | IAT per DLL, DLL order, descriptor order, `.text` (objects, members, thunks) all exact; /opt:ref and import-lib+static mixed libs included |

## sh3.exe

* **DLL order in the IAT.** The DLL runs in the IAT are in `_mbscmp` order of
  the DLL names: ADVAPI32, DrawLib, FileManager, Intro, KERNEL32, Kernel,
  MSVCP71, MSVCR71, MessageNet, MissionEngine, SHELL32, SimData, StateMachine,
  USER32, Utils, VERSION, WSOCK32, movietex. The import directory keeps load
  order. This matches the model.

* **The qsort input.** It is one array of 651 entries plus 18 null thunks
  (669 elements). So the order inside Kernel.dll depends on how many entries
  every other DLL has and on when each was pulled.

* **Why InSector is Kernel's first IAT entry.** Kernel.dll has 62 thunks at
  `0x517f64..0x5180d2`. They were pulled in a later round, after the MSVCR71
  startup members and before the StateMachine/VERSION thunks. Their IAT slots,
  in pull order, are:

      217 216 215 214 211 210 208 ... 27 26 25 ... 17 14 0 29 30 43 44 ... 82 83

  This is how a quicksort partition swap looks. Late elements sit at the
  right-hand end of the array. As `higuy` walks down and `loguy` walks up, they
  are exchanged one for one with slots on the left. That creates a long
  descending run and then an ascending run. `?InSector@sSectorAlignedBox@...`
  (thunk `0x518072`) is simply the element whose swap partner was the lowest
  Kernel position.
  - No object needs to reference InSector early.
  - Slot 0 is an artefact of the sort, not of the reference order.
  - The same signature appears in SimData, MessageNet, FileManager, Utils,
    DrawLib and MSVCR71.

* **What reference order reproduces the IAT.** The permutation depends only on
  the DLL label of each pull. `linkorder.invert_iat(keyseq, iat)` turns the
  original IAT back into the exact pull order, and is tested to be exact.
  - So the objects must reference each DLL's imports in that inverted order:
    first-reference order inside each round-1 block, and the load order of
    late static members for later rounds.
  - Just as important, the per-round pull count of every DLL must match the
    original. A different count changes the permutation of every DLL, not only
    the one that changed.

* **What the scratch search found.** A search over 3-round splits produced a
  best of 39 violations out of 232 thunk-order constraints, not zero. Those
  splits covered Kernel, KERNEL32, USER32, StateMachine, VERSION, ADVAPI32,
  SHELL32, SimData, the MSVCR71/MSVCP71 null-thunk positions, and others. So
  the original label sequence is not yet pinned down. It contains late pulls
  that left no thunk: `__imp_`-only pulls from msvcrt/msvcprt startup members
  and from static libs between rounds. The 4 SimData thunks at `0x519ff2` show
  that a third round existed.

* **The practical route.**
  1. Relink with the real libraries and `/verbose`.
  2. Take the DLL label sequence of the `Found`/`Loaded` lines. Equivalently,
     use `predict()` with the real library dictionaries.
  3. Call `invert_iat(labels, original_iat)`.
  4. Compare the result with the relink's pull order. Every mismatch is an
     object whose reference order, or a library whose position, differs from
     the original.
