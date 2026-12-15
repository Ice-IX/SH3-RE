#!/bin/sh
# cov.sh LOG IMAGE NEWDLL emucheck-args... : p2emu.py (re/tools/emucheck.py plus ORIGVA=NEWVA pairs) with the
# branch-edge recorder of site/sitecustomize.py on (LOG: JSON lines, read by p2cov.py).  Import pops of the
# other game DLLs from our builds in $P2_OUT/all (build_all_dlls.py output; default E:/SH3/build/p2).
LOG=$1; IMAGE=$2; NEW=$3; shift 3
HERE=$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)     # a Windows path for python (Git Bash: pwd -W)
P2_OUT=${P2_OUT:-E:/SH3/build/p2}
ORIG=$(python -c "import sys;sys.path.insert(0,'$HERE/../../tools');import dll_recipes;print(dll_recipes.RECIPES['$IMAGE']['original'])")
PYTHONPATH=$HERE/site BRANCHCOV_LOG=$LOG BRANCHCOV_ORIG="$ORIG" BRANCHCOV_NEW="$NEW" \
  python "$HERE/p2emu.py" "$@" --image $IMAGE --new $NEW --dlls "$P2_OUT/all"
