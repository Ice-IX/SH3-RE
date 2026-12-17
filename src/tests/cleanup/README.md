# The cleanup's checks (C0)

The tools of `docs/cleanup/CLEANUP_WORKPLAN.md` section 1. Paths are relative to the repository; `build\` is the
worktree's build folder.

| File | Check |
|---|---|
| `v1_compare.py BEFORE AFTER` | **V1**: every function of every image the same code (capstone over the images and their `.map` files; relocated addresses and branch targets compared by symbol; `new(__FILE__, __LINE__)` line numbers masked) |
| `../diff/run_diff.py --ref DIR --exact` | **V2**: the differential harness against a stored VS2022 column, zero tolerance. In a worktree set SH3_ROOT / SH3_UBI to it and SH3_CLTMP_ROOT=E:\SH3\build\tmp (else VC7.1 reads the main checkout's headers) |
| `v1_lineonly.py V1JSON` | (from `v1_compare.py --json`) every changed function differs only in __LINE__ immediates and the branch offsets they shift (comment / padding edits) |
| `x87chk.py BEFORE AFTER V1LOG` | the changed functions whose x87 arithmetic grew (a st(0) value chained unrounded after a rounding device went) |
| `v3_compare.py BEFORE AFTER` | **V3**: the dumps and logs of the same new mission played by both builds, zero tolerance |
| `inventory.py [--by-module]` | the section-2 counts on the current sources (progress of each group) |
| `comdat_dups.py build\vs2022\Release\obj > dups.txt` | COMDAT functions with different bodies in the objects of one image (relocations compared by symbol) |
| `comdat_triage.py build\vs2022\Release\obj dups.txt` | per such function, SAME when every copy reaches the same external calls and data (the module's out-of-line functions expanded; vtables and constants ignored), else DIFF with the difference |
| `comdat_dis.py OBJ NAME` | one COMDAT function of an object, disassembled, relocations by symbol |
| `statedump_emu.py BEFORE AFTER` | StateDump's world dump of both sh3.exe builds run in unicorn on one synthetic world (every dword holds its address): every key and the field it read, compared (the BEFORE keys through re/tools/statedump_rules.py RENAMES); the proof for a V1 change in StateDump.cpp |
| `memacc.py BEFORE AFTER IMAGE V1LOG` | per V1-changed function: the globals it stores to (as often) and reads, before against after (gameinfo.cpp's crew group by offset); with call_seq.py / float_ops.py the proof that a change is codegen-only |

## The baselines (built in C0, at the commit in `build\cleanup_base\BASE_COMMIT.txt`)

* `build\cleanup_base\images\`: the VS2022 Release images and maps (V1's BEFORE).
* `build\cleanup_base\diff_full\`, `diff_quick\`: the VS2022 column of `run_diff.py` (full / `--quick`), for V2.
* `build\vc71_ref\full\`, `quick\`: the frozen VC7.1 column, the 1.4b reference of `run_diff.py` from now on
  (section 5 of the plan): the VC7.1 build is still built and run, its results are no longer used.

None of them is in git (`build\` is ignored). A stored column checks that it is used with the settings it was stored
with (seed, sizes, `--quick`) and that the image cases are the same.

## Per change

```
build_vs.cmd -Tools E:\tools
python -I src\tests\cleanup\v1_compare.py build\cleanup_base\images build\vs2022\Release
```

* V1 PASS: done.
* V1 lists changed functions: if any of them computes with floats (or calls something that does),
  ```
  python -I src\tests\diff\run_diff.py --quick --vs-images build\vs2022\Release --ref build\cleanup_base\diff_quick --exact
  ```
  must report every table `PASS (exact)`; otherwise rework the change until it does, or drop it and record it.
  The changed functions also need cases in the harness when it has none for them: say so in the commit.
* Once the commit is made, advance V1's baseline (the behaviour is unchanged, so the stored diff columns stay):
  copy `build\vs2022\Release\*.exe *.dll *.act *.map` to `build\cleanup_base\images\` and add the commit to
  `BASE_COMMIT.txt`.

## Per group (C1 ... C10)

* The full V2: `run_diff.py --vs-images build\vs2022\Release --ref build\cleanup_base\diff_full --exact`.
* The 1.4b comparison under the pass rules: `run_diff.py --vs-images build\vs2022\Release --ref build\vc71_ref\full`
  (same verdicts as at the baseline: 270 PASS, 6 KNOWN DIFF).
* V3: the same new mission with `[Debug] StateDump=1`, `MessageLog=1`, `RandomLog=N` on the baseline build and on
  the new one, the files of each run copied to a folder, then
  `python -I src\tests\cleanup\v3_compare.py RUN_BEFORE RUN_AFTER --maps-before build\cleanup_base\images --maps-after build\vs2022\Release`.
* The native suites (`src\tests\run_all.py`) on both toolchains.
* `inventory.py` before and after, the numbers in the group's report.
