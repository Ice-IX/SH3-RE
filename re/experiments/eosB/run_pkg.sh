#!/bin/sh
# run_pkg.sh PKG: re-runs one wave-1 / wave-2 package's evidence against the eosB build with the generic
# branch-edge recorder (eosB/site) on; edges to E:/SH3/build/eosB/cov/PKG*.jsonl, logs to E:/SH3/build/eosB/log/.
# Packages with their own recorder (p1, p2, p3, p6, p7, p8, p9, p10, p11, p12) are run by their own scripts.
PKG=${1:?usage: run_pkg.sh PKG}
B=E:/SH3/build/eosB
ALL=${EOSB_ALL:-$B/b2}        # build_all_dlls.py output (b2: the fresh build after the VM crash, BirdCtrl fix in)
RE=E:/SH3/re
mkdir -p $B/cov $B/log $B/orig
export PYTHONPATH="$(cd "$RE/experiments/eosB/site" && pwd -W)" EOSB_COV_OUT=$ALL
for f in EnvSim.act Particles.act SH3Controllers.act; do [ -f $B/orig/$f ] || cp E:/SH3/vanilla/steam/$f $B/orig/; done
case $PKG in
p4)
    cd $RE
    export EOSB_COV_LOG=$B/cov/p4_runs.jsonl
    for fp in 0x037f 0x027f 0x007f; do
        timeout 5400 sh experiments/p4/runs.sh $ALL/particles/Particles.act $ALL/envsim/EnvSim.act --fpcw $fp
    done > $B/log/p4_runs.txt 2>&1
    export EOSB_COV_LOG=$B/cov/p4_env.jsonl
    timeout 5400 sh experiments/p4/runs_env.sh $ALL/envsim/EnvSim.act > $B/log/p4_env.txt 2>&1
    export EOSB_COV_LOG=$B/cov/p4_envb.jsonl
    timeout 5400 sh experiments/p4/runs_envb.sh $B/orig/EnvSim.act $ALL/envsim/EnvSim.act > $B/log/p4_envb.txt 2>&1
    export EOSB_COV_LOG=$B/cov/p4_envb2.jsonl
    DLLS=$ALL timeout 5400 sh experiments/p4/runs_envb2.sh $B/orig/EnvSim.act $ALL/envsim/EnvSim.act > $B/log/p4_envb2.txt 2>&1
    ;;
p1)
    unset PYTHONPATH
    rm -f $ALL/cov/*.jsonl
    cd $RE/experiments/p1 && timeout 21600 sh runs.sh $ALL > $B/log/p1.txt 2>&1 ;;
p2)
    unset PYTHONPATH
    cd $RE/experiments/p2 && timeout 10800 sh runall.sh $B/p2 > $B/log/p2.txt 2>&1 ;;
p3)
    unset PYTHONPATH
    export P3_WORK=$B/p3w NEWDIR=base
    rm -f $B/p3w/cov/*.jsonl
    cd $RE/experiments/p3 && for s in ev_utils ev_em ev_em2 ev_sd ev_sd2; do
        echo "== $s"; timeout 7200 sh $s.sh; echo "exit $?"; done > $B/log/p3.txt 2>&1 ;;
p5)
    unset PYTHONPATH
    export P5COVDIR=$B/p5/cov P5ORIG=$B/p5/orig/SH3Controllers.act
    rm -f $B/p5/cov/*.jsonl
    cd $RE/experiments/p5 && timeout 10800 sh cases.sh $B/p5/SH3Controllers.act > $B/log/p5.txt 2>&1 ;;
p6)
    export H6_NEW=$ALL/sh3collisions/SH3Collisions.act EMUCHECK_FPX=1
    unset PYTHONPATH
    cd $RE/experiments/p6col && timeout 10800 python cases6.py --cov $B/cov/p6.jsonl all > $B/log/p6.txt 2>&1 ;;
p7)
    unset PYTHONPATH
    cd $RE/experiments/p7col && timeout 10800 python runcases.py $B/col/SH3Collisions.act --cov $B/cov/p7.jsonl --jobs 1 > $B/log/p7.txt 2>&1 ;;
p8)
    unset PYTHONPATH
    cd $RE/experiments/p8sim && timeout 10800 python runcases.py $B/sim/SH3Sim.act --cov $B/cov/p8.jsonl --jobs 1 > $B/log/p8.txt 2>&1 ;;
p9)
    export H9_NEW=$ALL/sh3sim/SH3Sim.act EMUCHECK_FPX=1
    unset PYTHONPATH
    # one function per process (the edges are written at exit; a timeout kill of `all` would lose them all)
    cd $RE/experiments/p9 && for f in $(python -c "import sys; sys.path.insert(0, '.'); import cases9_defs; from c9lib import CASES; print(' '.join(CASES))"); do
        timeout 5400 python -u cases9.py --cov $B/cov/p9.jsonl.$f $f; echo "exit $? $f"; done > $B/log/p9.txt 2>&1 ;;
p10)
    unset PYTHONPATH
    export P10_KERNEL=$ALL/kernel/Kernel.dll
    cd $RE/experiments/p10sim && timeout 10800 python runcases.py $B/sim/SH3Sim.act --cov $B/cov/p10.jsonl --jobs 1 > $B/log/p10.txt 2>&1 ;;
p11)
    mkdir -p $B/p11
    cp $ALL/sound/Sound.act $ALL/sound/Sound.map $B/p11/
    [ -d $B/p11/deps ] || cp -r $B/base $B/p11/deps        # emucheck's default --dlls: NEW's dir/deps
    export EOSB_COV_LOG=$B/cov/p11.jsonl
    cd $RE/experiments/p11 && REC=0 timeout 10800 sh runall.sh $B/p11 > $B/log/p11.txt 2>&1 ;;
p12)
    mkdir -p $B/p12
    cp $ALL/multiplayer/Multiplayer.act $ALL/multiplayer/Multiplayer.map $B/p12/
    [ -d $B/p12/deps ] || cp -r $B/base $B/p12/deps
    unset PYTHONPATH
    cd $RE/experiments/p12 && P12_RECORD=0 timeout 10800 sh runall.sh $B/p12 > $B/log/p12.txt 2>&1 ;;
kernel)
    export EOSB_COV_LOG=$B/cov/kernel.jsonl
    cd $RE/experiments/kread && timeout 10800 sh reverify.sh $ALL/kernel $B/log/kernel > $B/log/kernel.txt 2>&1 ;;
*)
    echo "unknown package $PKG"; exit 2 ;;
esac
echo "run_pkg $PKG done"
