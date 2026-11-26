"""fndiff.py A.act B.act SYMBOL: the instruction streams of one function of two of our builds side by side
(addresses masked as p8sim/fncmp.py does), only the differing lines with context.  (N2 analysis aid.)"""
import difflib
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'p8sim'))
import fncmp  # noqa: E402

a, b, sym = sys.argv[1:4]
ta, tb = fncmp.table(a), fncmp.table(b)
for line in difflib.unified_diff(ta[sym], tb[sym], 'A', 'B', n=3, lineterm=''):
    print(line)
