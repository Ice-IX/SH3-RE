"""Try source variants of one function in a SimData TU (SIMDATA-A helper).

Usage: simdata_variant.py <tu.cpp> <addr> <variants.txt>
variants.txt holds blocks separated by a line '=====': the first block is the text
to replace (must occur exactly once in the TU); every following block is a candidate
replacement.  Each candidate is compiled with sh3match and the status of <addr> is
printed; the TU is restored afterwards.
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    tu, addr, vf = argv[0], int(argv[1], 16), argv[2]
    blocks = open(vf).read().split('\n=====\n')
    orig_text = open(tu).read()
    old = blocks[0]
    if orig_text.count(old) != 1:
        raise SystemExit('pattern occurs %d times' % orig_text.count(old))
    rep = os.path.join(r'E:\SH3\re\progress\simdata', os.path.relpath(
        os.path.abspath(tu), r'E:\SH3\src\silenthunter_root')).rsplit('.', 1)[0] + '.json'
    try:
        for i, new in enumerate(blocks[1:], 1):
            open(tu, 'w').write(orig_text.replace(old, new))
            out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            st = '?'
            try:
                for f in json.load(open(rep))['functions']:
                    if int(f['address'], 16) == addr:
                        st = '%s sim=%s bytes=%s' % (f['status'], f.get('similarity'), f.get('byte_diffs'))
            except (OSError, ValueError):
                pass
            if 'error' in out and 'annotated' not in out:
                st = 'COMPILE ERROR'
            print('variant %d: %s' % (i, st))
    finally:
        open(tu, 'w').write(orig_text)


if __name__ == '__main__':
    main(sys.argv[1:])
