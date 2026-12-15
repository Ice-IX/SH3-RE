# re/archive

The reconstruction's matching tooling, moved here by cleanup C10 (docs/cleanup/CLEANUP_WORKPLAN.md) when the
functional build stopped needing it:

| Folder | What |
|---|---|
| `tools/` | The matching, relinking and analysis tools (sh3match, ltcgmatch, relink, hybrid, fullarray, build_cp, build_sh3exe, the codegen models, the one-off experiment tools) with their README, and the data only they read (pinned matches, FUNC-EQ records, the bogus / extra function starts, sh3.exe's recorded link order). |
| `layouts/` | The relink layouts of every image (the byte-identical and the from-source ones). |
| `tests/` | Their regression tests (the relink tests, the matcher's and models' tests). |
| `docs/` | The reconstruction's per-image notes and status. |
| `experiments/` | The FUNC-EQ evidence harnesses of the DLL rebuild (except fpmeasure, p9, k1emu and k4emu, which re/tests/test_float_restore.py and test_emucheck.py run: they stay in re/experiments). |

**Kept for reading.** Nothing here is maintained or run by the build or the tests, and the tools do not run from
this folder: they import each other and their data from re/tools and re/layouts. To run them, check out tag
`v1.3` (the last commit that builds the byte-identical images; the reconstruction line continues on
SH3-Premodernization-Precrashfix). Paths in these files are the ones they had before the move.
