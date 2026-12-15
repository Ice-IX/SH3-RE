"""Annotated functions of SH3Controllers / Sound that the from-source link does not contain
(dropped by /OPT:REF because nothing references them, or not emitted), with the original size
estimate of res_sizes.py (distance to the next annotated function).

    python re/tools/scs_missing.py sh3controllers|sound [--layout PATH]
"""
import glob
import io
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tests'))

LAYOUTS = {'sh3controllers': 'sh3controllers_src.py', 'sound': 'sound_src.py'}


def main(argv):
    import relink
    import relinktmp
    key = argv[0]
    layout = argv[argv.index('--layout') + 1] if '--layout' in argv else LAYOUTS[key]
    out = relinktmp.mkdtemp('scs_missing_')
    buf = io.StringIO()
    old = sys.stdout
    sys.stdout = buf
    try:
        relink.main([os.path.join(RE, 'layouts', layout), '--out', out])
    finally:
        sys.stdout = old
    maps = glob.glob(os.path.join(out, '*.map'))
    if not maps:
        print(buf.getvalue()[-2000:])
        shutil.rmtree(out, ignore_errors=True)
        return 1
    syms = set()
    for line in open(maps[0], errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+[0-9a-f]{8}', line)
        if m:
            syms.add(m.group(1))
    shutil.rmtree(out, ignore_errors=True)
    funcs = []
    for p in glob.glob(os.path.join(RE, 'progress', key, '**', '*.json'), recursive=True):
        try:
            r = json.load(open(p))
        except Exception:
            continue
        for f in r.get('functions', []):
            funcs.append((int(f['address'], 16), f.get('symbol'), f.get('status'), r.get('tu', '')))
    funcs.sort()
    starts = [f[0] for f in funcs]
    tot = 0
    for i, (a, s, st, tu) in enumerate(funcs):
        if s and s not in syms:
            size = (starts[i + 1] - a) if i + 1 < len(starts) else 0
            tot += size
            print('%08x %5d %-5s %-20s %s' % (a, size, (st or '')[:5], os.path.basename(tu)[:20], s[:80]))
    print('total ~%d bytes' % tot)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
