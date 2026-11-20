"""Try source variants of one function in a FileManager TU.

Usage: python fm_try.py TU.cpp ADDR variants.txt [--sym SUBSTR] [--keep N]
variants.txt: variants separated by lines '=====' ; each variant is the full replacement text
for the function that follows the annotation '// FUNCTION: FILEMANAGER 0xADDR' (up to the
next '// FUNCTION' / '// STUB' annotation or '#include' line).  The TU file itself is
rewritten for each variant (edit in place) and restored afterwards; --keep N leaves variant N
(0-based) in place.
Without --sym the result line of mission_match is printed; with --sym the compiled function
whose symbol contains SUBSTR is compared directly with the original at ADDR (relocated
fields masked): "diff=<bytes> size=<ours>/<orig>".
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))


def direct(tu, sub, addr):
    """Compile tu and compare the function whose symbol contains sub with the original at addr
    (relocated fields masked); returns 'diff=<bytes> size=<ours>/<orig>'."""
    import sh3match as sm
    from coff import CoffObject
    from fm_dis import FM
    proj, cfg = sm.find_build_json(tu)
    obj = os.path.join(os.environ.get('TEMP', '.'), 'fm_try.obj')
    if os.path.exists(obj):
        os.remove(obj)
    sm.compile_tu(tu, proj, cfg, obj)
    o = CoffObject.load(obj)
    for sec in o.sections:
        if not (sec.chars & 0x20):
            continue
        for s in o.symbols:
            if s.secnum == sec.index and sub in s.name and s.value == 0:
                data = bytearray(sec.data)
                mask = set()
                for r in sec.relocs:
                    mask.update(range(r.offset, r.offset + 4))
                fm = FM()
                st = fm.starts()
                hi = min(x for x in st + [fm.thi] if x > addr)
                orig = fm.rd(addr, hi - addr).rstrip(b'\xcc')
                d = sum(1 for i in range(max(len(data), len(orig)))
                        if i not in mask and (i >= len(data) or i >= len(orig) or data[i] != orig[i]))
                return 'diff=%d size=%d/%d' % (d, len(data), len(orig))
    return 'symbol not found'


def main(argv):
    keep = sym = None
    if '--keep' in argv:
        i = argv.index('--keep')
        keep = int(argv[i + 1])
        del argv[i:i + 2]
    if '--sym' in argv:
        i = argv.index('--sym')
        sym = argv[i + 1]
        del argv[i:i + 2]
    tu, addr, vf = argv
    addr = addr.lower().replace('0x', '')
    src = open(tu).read()
    m = re.search(r'// (FUNCTION|STUB): FILEMANAGER 0x%s\n' % addr, src)
    start = m.end()
    nxt = re.compile(r'^(// (FUNCTION|STUB):|#include|// @@END)', re.M)
    m2 = nxt.search(src, start)
    end = m2.start() if m2 else len(src)
    variants = [v.strip('\n') + '\n\n' for v in open(vf).read().split('=====\n')]
    try:
        for n, v in enumerate(variants):
            open(tu, 'w').write(src[:start] + v + src[end:])
            if sym:
                try:
                    print('variant %d: %s' % (n, direct(tu, sym, int(addr, 16))))
                except SystemExit as e:
                    print('variant %d: compile error %s' % (n, e))
                continue
            r = subprocess.run([sys.executable, os.path.join(os.path.dirname(__file__), 'mission_match.py'), tu],
                               capture_output=True, text=True, cwd=os.path.dirname(os.path.abspath(tu)))
            line = [l for l in r.stdout.splitlines() if addr in l.lower()[:20]]
            tot = r.stdout.strip().splitlines()[-1] if r.stdout.strip() else r.stderr[-300:]
            print('variant %d: %s | %s' % (n, line[0] if line else '?', tot))
    finally:
        if keep is not None:
            open(tu, 'w').write(src[:start] + variants[keep] + src[end:])
        else:
            open(tu, 'w').write(src)


if __name__ == '__main__':
    main(sys.argv[1:])
