#!/bin/sh
# allmodes.sh OUTROOT: build_cp.py in every mode (N1: "every CP mode exits 0"), one after the other; then
# check_cp_compat.py on the modes with the GWX block.  One log per mode, OUTROOT/<mode>.log, ending "exit N".
R=$1
run() {
    name=$1; shift
    timeout 1800 python E:/SH3/re/tools/build_cp.py "$R/$name" --no-icon --jobs 2 "$@" > "$R/$name.log" 2>&1
    echo "exit $?" >> "$R/$name.log"
}
rm -f "$R/allmodes.done"
run m_cpmod --mode cp+mod
timeout 600 python E:/SH3/re/tools/check_cp_compat.py "$R/m_cpmod" > "$R/m_cpmod.compat" 2>&1; echo "exit $?" >> "$R/m_cpmod.compat"
run m_cp --mode cp
timeout 600 python E:/SH3/re/tools/check_cp_compat.py "$R/m_cp" > "$R/m_cp.compat" 2>&1; echo "exit $?" >> "$R/m_cp.compat"
run m_cpng --mode cp --no-gwx-compat
run m_mod --mode mod
run m_cpmodng --mode cp+mod --no-gwx-compat
echo done > "$R/allmodes.done"
