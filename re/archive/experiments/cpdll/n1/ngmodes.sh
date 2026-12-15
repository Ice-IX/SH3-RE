#!/bin/sh
# ngmodes.sh OUTROOT: the two --no-gwx-compat modes of build_cp.py (allmodes.sh's second half), logs as there.
R=$1
run() {
    name=$1; shift
    timeout 1800 python E:/SH3/re/tools/build_cp.py "$R/$name" --no-icon --jobs 2 "$@" > "$R/$name.log" 2>&1
    echo "exit $?" >> "$R/$name.log"
}
rm -f "$R/ngmodes.done"
run m_cpng --mode cp --no-gwx-compat
run m_cpmodng --mode cp+mod --no-gwx-compat
echo done > "$R/ngmodes.done"
