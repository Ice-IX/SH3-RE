#!/bin/sh
# cov.sh LOG IMAGE NEWDLL emucheck-args... : p11emu.py (re/tools/emucheck.py plus ORIGVA=NEWVA pairs) with the
# branch-edge recorder of site/sitecustomize.py on (LOG: JSON lines, read by p11cov.py).  Copy of package p2's
# cov.sh.  Import pops of the other game DLLs from our builds in $P11_OUT/deps (build_dll.py's dependencies;
# default E:/SH3/build/p11/out).
LOG=$1; IMAGE=$2; NEW=$3; shift 3
HERE=$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)     # a Windows path for python (Git Bash: pwd -W)
P11_OUT=${P11_OUT:-E:/SH3/build/p11/out}
ORIG=$(python -c "import sys;sys.path.insert(0,'$HERE/../../tools');import dll_recipes;print(dll_recipes.RECIPES['$IMAGE']['original'])")
PYTHONPATH=$HERE/site BRANCHCOV_LOG=$LOG BRANCHCOV_ORIG="$ORIG" BRANCHCOV_NEW="$NEW" \
  python "$HERE/p11emu.py" "$@" --image $IMAGE --new $NEW --dlls "$P11_OUT/deps"
