#!/bin/sh
# cases.sh OUT: the out-of-line header copies of the functional Kernel.dll against the original's
# (kcompose, docs/dll-rebuild/KERNEL_ASSESSMENT.md section 13), memory reads compared, at 53-bit (0x027f)
# and 24-bit (0x007f) x87 precision:
#   * ComposeTransform 0x10001180, RelativeTransform 0x100011f0, TransformPoint 0x10001120 by emucheck
#     (LTCG register arguments eax / ecx / edx: emucheck's generated registers), 1000 cases per run;
#   * sObject::Action 0x1000e7e0 on hand-made objects (objgen.py) with the out-of-line ComposeTransform and
#     MatrixProduct EXECUTED on both sides (k3emu --follow), so the whole transform chain is compared.
# Every run must print PASS; exit 1 otherwise.  On a build before kernel_msaa3 the 24-bit ComposeTransform
# and Action runs fail (about 1 case in 3 / 1 in 5).
OUT=${1:?usage: cases.sh OUT}
HERE=$(cd "$(dirname "$0")" && pwd)
T=$HERE/../../tools
NEW="$OUT/Kernel.dll"
CT='?ComposeTransform@@YAXAAUTransform3D@@00@Z'
CTVA=$(grep -F " $CT " "$OUT/Kernel.map" | awk '{print $3}')
FAILS=0
chk() {
    r=$(printf '%s\n' "$2" | grep -- '-> \(PASS\|FAIL\)' | tail -n 1)
    echo "$1: $r"
    case "$r" in *"-> PASS"*) ;; *) FAILS=$((FAILS + 1)) ;; esac
}
for cw in 0x037f 0x027f 0x007f; do
    for s in 1 7; do
        for f in "$CT" '?RelativeTransform@@YAXAAUTransform3D@@00@Z' '?TransformPoint@@YAXAAUTransform3D@@AAY02M1@Z'; do
            chk "$f fpcw $cw seed $s" "$(python "$T/emucheck.py" "$f" --new "$NEW" --cases 1000 --seed $s --fill floats --fpcw $cw 2>&1)"
        done
        chk "sObject::Action chain fpcw $cw seed $s" "$(python "$HERE/../k3emu/k3emu.py" '?Action@sObject@@UAEXM@Z' \
            --new "$NEW" --cases 500 --seed $s --fpcw $cw --ecx k:0x20000000 --args f:0:1 --gen "$HERE/objgen.py" \
            --follow 10001180=$CTVA --follow 1000a930 2>&1)"
    done
done
echo "kcompose cases.sh: $FAILS run(s) not PASS"
[ "$FAILS" -eq 0 ]
