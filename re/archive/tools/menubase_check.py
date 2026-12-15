r"""Run sh3match.py on a menubase TU, then check that every MATCH also has the
original function's size (sh3match only compares the compiled bytes, so a
compiled function that is a strict prefix of the original would pass).

Usage: menubase_check.py <tu.cpp> [--show]
"""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
import menubase_dis as md  # noqa: E402

TOOLS = os.path.dirname(os.path.abspath(__file__))


def main(argv):
    cpp = argv[0]
    r = subprocess.run([sys.executable, os.path.join(TOOLS, 'sh3match.py')] + argv,
                       capture_output=True, text=True)
    sys.stdout.write(r.stdout)
    sys.stderr.write(r.stderr)
    tu = os.path.relpath(os.path.abspath(cpp), r'E:\SH3\src\silenthunter_root')
    rep = os.path.join(r'E:\SH3\re\progress\sh3exe', os.path.dirname(tu),
                       os.path.splitext(os.path.basename(tu))[0] + '.json')
    if not os.path.exists(rep):
        return 1
    data = json.load(open(rep))
    bad = 0
    for f in data['functions']:
        if f.get('status') != 'MATCH':
            continue
        a = int(f['address'], 16)
        if not 0x4c9000 <= a < 0x4d6640:
            # outside the swept range: the original must continue with int3 padding
            # up to the next 16-byte boundary right after the compiled length
            end = a + f['size']
            pad = md.img.read(end, (-end) & 0xF)
            if any(b != 0xCC for b in pad):
                print('SIZE  %08x compiled %d is not followed by int3 padding' % (a, f['size']))
                bad += 1
            continue
        orig = md.fend(a) - a
        if f.get('size') is not None and f['size'] < orig:
            # the compiled function may legitimately end with int3 padding of its own
            tail = md.img.read(a + f['size'], orig - f['size'])
            if any(b != 0xCC for b in tail):
                print('SIZE  %08x compiled %d < original %d' % (a, f['size'], orig))
                bad += 1
    if bad:
        print('%d MATCHes are only prefixes of the original' % bad)
    return 1 if bad else r.returncode


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
