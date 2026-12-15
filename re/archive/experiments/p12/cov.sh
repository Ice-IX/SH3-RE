#!/bin/sh
# cov.sh LOG NEWDLL emucheck-args... : p12emu.py (re/tools/emucheck.py plus ORIGVA=NEWVA pairs) for
# Multiplayer.act with the branch-edge recorder of site/sitecustomize.py on (LOG: JSON lines, read by
# p12cov.py).  Package P12 (docs/dll-rebuild/P12.md); copied from re/experiments/p2/cov.sh.  Import pops of
# the other game DLLs from our builds in $P12_OUT/deps (build_dll.py multiplayer $P12_OUT).
LOG=$1; NEW=$2; shift 2
HERE=$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)     # a Windows path for python (Git Bash: pwd -W)
P12_OUT=${P12_OUT:-E:/SH3/build/p12/out}
ORIG=$(python -c "import sys;sys.path.insert(0,'$HERE/../../tools');import dll_recipes;print(dll_recipes.RECIPES['multiplayer']['original'])")
PYTHONPATH=$HERE/site BRANCHCOV_LOG=$LOG BRANCHCOV_ORIG="$ORIG" BRANCHCOV_NEW="$NEW" \
  python "$HERE/p12emu.py" "$@" --image multiplayer --new $NEW --dlls "$P12_OUT/deps"
