r"""argsite.py BUILD IMAGE ORIGVA KEY [N]: the call sites of one argaudit.py FLAG side by side: every call with
that key (e.g. 'vslot 17', 'imp kernel.dll!?EngAlloc@@YAPAXIPBDH@Z', 'reg call') in the FUNC-EQ function at the
original address ORIGVA and in ours, each with the N (default 14) instructions before it in address order."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import argaudit as A  # noqa: E402


def sites(img, start, end, key, n):
    out, hist = [], []
    va = start
    while va < end:
        i = img.ins(va)
        if i is None:
            break
        hist.append(i)
        if i.mnemonic == 'call' and img.target_key(i, start) == key:
            out.append(hist[-n - 1:])
        va += i.size
    return out


def main(argv):
    build, image, ova, key = argv[0], argv[1], int(argv[2], 16), argv[3]
    n = int(argv[4]) if len(argv) > 4 else 14
    rec = A.dll_recipes.RECIPES[image]
    new = os.path.join(build, image, os.path.basename(rec['original']))
    mp = os.path.splitext(new)[0] + '.map'
    ours = {}
    for line in open(mp, encoding='latin1'):
        m = A.MAPLINE.match(line)
        if m:
            ours.setdefault(m.group(1), int(m.group(2), 16))
    feq = A.progress.func_eq_entries(rec['image'])
    sym = feq['%08x' % ova]['symbol']
    onames = {int(k, 16): e['symbol'] for k, e in feq.items() if e.get('symbol')}
    N = A.Img(new, {v: k for k, v in ours.items()})
    O = A.Img(rec['original'], onames)
    vn = ours[sym]
    for side, img, va, names in (('ORIGINAL', O, ova, sorted(onames)), ('OURS', N, vn, sorted(set(ours.values())))):
        end = A.extents(names, va)
        print('=====', side, '%08x' % va, sym)
        for s in sites(img, va, end, key, n):
            for i in s:
                print('  %x: %s %s' % (i.address, i.mnemonic, i.op_str))
            print('  --')


if __name__ == '__main__':
    main(sys.argv[1:])
