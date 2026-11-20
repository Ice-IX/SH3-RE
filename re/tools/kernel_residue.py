"""Byte residue of a Kernel.dll relink, bucketed by region of the original image.

Usage: kernel_residue.py [<relinked dll>] [--json out.json]
Regions come from layouts/kernel.py (TUS, game data blocks, D3DX, cServer, CRT) plus the
linker-generated tables (IAT, import directory/INT/hint-name, export directory, .reloc).
"""
import argparse
import collections
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from image import Image  # noqa: E402

ORIG = r'E:\SH3\GWX\Kernel.dll'


def regions():
    """[(start va, end va, name)] (end exclusive), first match wins."""
    import importlib.util
    spec = importlib.util.spec_from_file_location('kernel_layout_consts', os.path.join(
        os.path.dirname(HERE), 'layouts', 'kernel.py'))
    # read the constants without running the layout (assemble() links nothing, but compiles TUs)
    src = open(spec.origin).read().split('# ---------------------------------------------------------------------------- configuration')[0]
    ns = {'__file__': spec.origin}
    exec(compile(src, spec.origin, 'exec'), ns)
    out = [(lo, hi, 'text:' + name) for name, lo, hi, cpp in ns['TUS']]
    out += [(ns['D3D9_THUNK'], ns['D3D9_THUNK'] + 6, 'thunk:d3d9')]
    for sec, lo, hi, al in ns['X_SECTIONS']:
        out.append((lo, hi, 'd3dx9' + sec))
    for sec, lo, hi, al in ns['N_SECTIONS']:
        out.append((lo, hi, 'cServer' + sec))
    for key in ('G_RDATA', 'G_DATA', 'G_BSS', 'G_YC', 'G_YD', 'G_XCU'):
        lo, hi = ns[key]
        out.append((lo, hi, 'game:' + key[2:].lower()))
    out.append((ns['IAT'][0], ns['IAT'][1], 'IAT'))
    for lo, hi in ns['CRT_WINDOWS']:
        out.append((lo, hi, 'crt'))
    out += [(0x10056ad4, 0x100571d0, 'idata'), (0x100571d0, 0x1005e22c, 'edata')]
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('new', nargs='?', default=r'E:\SH3\build\relink\kernel\Kernel.dll')
    ap.add_argument('--json')
    a = ap.parse_args(argv)
    img = Image(ORIG)
    A = open(ORIG, 'rb').read()
    B = open(a.new, 'rb').read()
    regs = regions()
    counts = collections.Counter()
    n = min(len(A), len(B))
    for off in range(n):
        if A[off] == B[off]:
            continue
        name = None
        for sname, va, vs, raw, rs in img.sections:
            if raw <= off < raw + rs:
                v = va + off - raw
                for lo, hi, rn in regs:
                    if lo <= v < hi:
                        name = rn
                        break
                else:
                    name = sname + ':other'
                break
        counts[name or 'headers'] += 1
    if len(A) != len(B):
        counts['size'] += abs(len(A) - len(B))
    total = sum(counts.values())
    print('%d differing bytes (sizes %d / %d)' % (total, len(A), len(B)))
    for k, v in counts.most_common():
        print('  %-22s %d' % (k, v))
    if a.json:
        with open(a.json, 'w') as f:
            json.dump({'total': total, 'regions': dict(counts)}, f, indent=1)
    return total


if __name__ == '__main__':
    main(sys.argv[1:])
