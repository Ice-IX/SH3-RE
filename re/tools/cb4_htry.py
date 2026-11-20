"""cb_try.py for a header: apply each variant to <file> (any file, e.g. a header), run sh3match on
<TU.cpp> and print the sh3match line of <addr> plus the TU's match count.  The file is restored.

Usage: cb4_htry.py <TU.cpp> <file> <addr-hex> <variants.py>   (variants.py: OLD, VARIANTS)
"""
import os
import re
import subprocess
import sys


def main(argv):
    cpp, path, addr, vfile = argv[:4]
    addr = addr.lower().replace('0x', '')
    ns = {}
    exec(open(vfile).read(), ns)
    orig = open(path).read()
    if ns['OLD'] not in orig:
        raise SystemExit('OLD not found in ' + path)
    here = os.path.dirname(os.path.abspath(__file__))
    try:
        for i, v in enumerate([ns['OLD']] + ns['VARIANTS']):
            open(path, 'w').write(orig.replace(ns['OLD'], v, 1))
            out = subprocess.run([sys.executable, os.path.join(here, 'sh3match.py'), cpp],
                                 capture_output=True, text=True).stdout
            line = [ln for ln in out.splitlines() if re.match(r'(MATCH|DIFF) +%s ' % addr, ln)]
            tot = re.search(r': (\d+/\d+) annotated', out)
            print('%2d  %s  [%s]' % (i, line[0][:110] if line else '?', tot.group(1) if tot else '?'))
    finally:
        open(path, 'w').write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
