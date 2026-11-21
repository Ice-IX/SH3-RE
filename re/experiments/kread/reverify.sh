#!/bin/sh
# reverify.sh OUT [LOGDIR]: every differential-emulation run behind the 71 Kernel FUNC-EQ entries, with the
# memory-read comparison on (re/tools/emucheck.py "memory reads", docs/dll-rebuild/KERNEL_ASSESSMENT.md
# section 10).  OUT is a build_kernel.py output directory.  Runs, per package:
#   K1  emucheck / k1emu: seeds 1 and 7 and x87 24-bit precision, 300 cases each (K1.md section 1)
#   K2  k2emu/cases.py all, the sLight ctor's plain emucheck run
#   K3  k3emu/evidence.py (all 34 runs)
#   K4  k4emu/cases.sh
#   K5  test_texmgr_emu.py (default counts, and TEXMGR_EMU_FLAGS=1), the plain emucheck runs of the
#       sTexture ctor and GetPixels
#   kfinal  kbool/runs.sh (the flag / bool runs)
# Prints one line per run; the log of each block goes to LOGDIR (default OUT/reverify).  Exit 1 if any run
# did not PASS.
OUT=$(cd "${1:?usage: reverify.sh OUT [LOGDIR]}" && pwd)     # absolute: evidence.py runs in its own dir
LOG=${2:-$OUT/reverify}
mkdir -p "$LOG"
LOG=$(cd "$LOG" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
X=$HERE/..
T=$X/../tools
NEW="$OUT/Kernel.dll"
export EMUCHECK_READS=1
mkdir -p "$LOG"
FAILS=0
chk() {   # LABEL OUTPUT
    r=$(printf '%s\n' "$2" | grep -- '-> \(PASS\|FAIL\)' | tail -n 1)
    echo "$1: $r"
    case "$r" in *"-> PASS"*) ;; *) FAILS=$((FAILS + 1)); printf '%s\n' "$2" | tail -n 6 ;; esac
}
ec() { chk "emucheck $*" "$(python "$T/emucheck.py" "$1" --new "$NEW" $(shift; echo "$@") 2>&1)"; }
k1() { chk "k1 $*" "$(python "$X/k1emu/k1emu.py" --new "$NEW" "$@" 2>&1)"; }

echo "== K1" | tee "$LOG/k1.log"
for f in 10001f70 10002320 100040b0 10005250; do
    for o in "--seed 1" "--seed 7" "--seed 3 --fpcw 0x007f"; do ec $f --cases 300 $o; done
done 2>&1 | tee -a "$LOG/k1.log"
for f in 100048e0 10004a50 10004b00 10004ce0 10004dc0 10004fe0 100050d0 10005710 10005860 10005ab0; do
    for o in "--seed 1" "--seed 7" "--seed 3 --fpcw 0x007f"; do k1 $f --cases 300 $o; done
done 2>&1 | tee -a "$LOG/k1.log"
for f in 10004950 10004b80; do
    for o in "--seed 1" "--seed 7" "--seed 3 --fpcw 0x007f"; do k1 $f --cases 300 --tangents $o; done
    for o in "--seed 1" "--seed 7"; do k1 $f --cases 300 $o; done
done 2>&1 | tee -a "$LOG/k1.log"
for o in "--seed 1" "--seed 7" "--seed 3 --fpcw 0x007f"; do k1 10004ea0 --cases 300 --quat2m $o; done 2>&1 | tee -a "$LOG/k1.log"
for o in "--seed 1" "--seed 7" "--seed 3 --fpcw 0x007f" "--seed 4 --fpcw 0x007f"; do
    k1 10005310 --cases 300 --follow-new _ActionComposeOriginal $o
done 2>&1 | tee -a "$LOG/k1.log"

echo "== K2" | tee "$LOG/k2.log"
python "$X/k2emu/cases.py" all --new "$NEW" 2>&1 | tee -a "$LOG/k2.log"
ec 10006590 --cases 200 2>&1 | tee -a "$LOG/k2.log"

echo "== K3" | tee "$LOG/k3.log"
rm -f "$LOG/evidence.log"
K3_NEW="$NEW" K3_LOG="$LOG" python "$X/k3emu/evidence.py" >/dev/null 2>&1
cat "$LOG/evidence.log" >> "$LOG/k3.log"
grep -- '-> ' "$LOG/evidence.log" | sed 's/.*-> \(PASS\|FAIL\).*/\1/' | sort | uniq -c
N3=$(grep -c -- '-> FAIL' "$LOG/evidence.log"); R3=$(grep -c 'rc=[^0]' "$LOG/evidence.log")
[ "$N3" = 0 ] && [ "$R3" = 0 ] || FAILS=$((FAILS + 1))

echo "== K4" | tee "$LOG/k4.log"
sh "$X/k4emu/cases.sh" "$OUT" 2>&1 | tee -a "$LOG/k4.log" | grep -v -- '-> PASS'
grep -q -- '-> FAIL\|Traceback' "$LOG/k4.log" && FAILS=$((FAILS + 1))

echo "== K5" | tee "$LOG/k5.log"
python "$X/../tests/test_texmgr_emu.py" --dll "$NEW" 2>&1 | tee -a "$LOG/k5.log" || FAILS=$((FAILS + 1))
TEXMGR_EMU_FLAGS=1 python "$X/../tests/test_texmgr_emu.py" --dll "$NEW" 2>&1 | tee -a "$LOG/k5.log" || FAILS=$((FAILS + 1))
ec 10019610 --cases 40 2>&1 | tee -a "$LOG/k5.log"
ec 1001a720 --cases 40 2>&1 | tee -a "$LOG/k5.log"

echo "== kfinal flag runs" | tee "$LOG/kbool.log"
sh "$X/kbool/runs.sh" "$OUT" 2>&1 | tee -a "$LOG/kbool.log" | grep -v -- '-> PASS'
grep -q -- '-> FAIL\|Traceback' "$LOG/kbool.log" && FAILS=$((FAILS + 1))

for f in k1 k2 k5; do
    n=$(grep -c -- '-> FAIL\| FAIL \|: $\|[1-9][0-9]* failed\|[1-9][0-9]* different' "$LOG/$f.log")
    [ "$n" = 0 ] || FAILS=$((FAILS + 1))
done
echo "reverify: $FAILS failing block(s) (logs in $LOG)"
[ "$FAILS" = 0 ]
