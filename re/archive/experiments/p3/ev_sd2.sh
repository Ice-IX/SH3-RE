#!/bin/sh
# SaveLayer with the "EditorParams" literal paired by hand (emucheck's content translation misses it: the
# literal follows a double whose last byte is printable; reported to the coordinator).
cd "$(dirname "$0")"
P="--pop 3f500240=16 --pop 3f5002c0=16 --pop 3f500340=16 --pop 3f6000c0=8 --pop 3f600080=8"
printf 'x 0x1000b000 --cases 200 (EditorParams paired) '
P3_GEN=gen_misc.py:gen_savelayer sh run.sh simdata ev_sd 0x1000b000 --cases 200 $P --max-insns 100000 \
  --name EDITORPARAMS=1001aa28,1001aa20 2>&1 | grep -E " cases:" | sed -E 's/\(original side.*//'
