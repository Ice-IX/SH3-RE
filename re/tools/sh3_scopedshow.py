"""sh3_scopedshow.py <TU.cpp> <symbol-substring> <addr> <variants.py> <name> [regdiff args...] (worker AO)
Applies one variant of a sh3_scopedvariants.py file temporarily and prints sh3_regdiff output."""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
cpp, sym, addr, vfile, name = sys.argv[1:6]
extra = sys.argv[6:]
ns = {}
exec(open(vfile, encoding='latin1').read(), ns)
orig = open(cpp, encoding='latin1', newline='').read()
crlf = '\r\n' in orig
fix = (lambda t: t.replace('\r\n', '\n').replace('\n', '\r\n')) if crlf else (lambda t: t)
base = orig.find(fix(ns['ANCHOR']))
text = orig
for old, new in ns['VARIANTS'][name]:
    old, new = fix(old), fix(new)
    k = text.find(old, base)
    assert k >= 0, old[:60]
    text = text[:k] + new + text[k + len(old):]
try:
    open(cpp, 'w', encoding='latin1', newline='').write(text)
    r = subprocess.run([sys.executable, os.path.join(HERE, 'sh3_regdiff.py'), cpp, sym, addr] + extra,
                       capture_output=True, text=True)
    print(r.stdout, r.stderr[-2000:])
finally:
    open(cpp, 'w', encoding='latin1', newline='').write(orig)
