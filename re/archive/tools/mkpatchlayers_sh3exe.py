"""Split the GWX sh3.exe changes into provenance layers, using H.sie's own patch kit.

  vanilla  --[layer 1: H.sie V16B1]-->  hsie  --[layer 2: everything else in GWX]-->  GWX

Layer 1 target = H.sie's V16B1 delta (V16B1-Patch-Kit/tool/V16B1_NOSF, xdelta3/VCDIFF)
applied to the NOSF base it was built for (an unprotected 1.4b dump), decoded by vcdiff.py
with its window checksums verified; nothing from the kit is executed.  H.sie's output
already has the vanilla section layout, so vanilla -> hsie is a plain byte diff
(plus H.sie's appended sections), and hsie -> GWX is another.

Writes re/patches/sh3exe_layers.json and verifies vanilla+L1 == hsie, hsie+L2 == GWX.

Usage: python re/tools/mkpatchlayers_sh3exe.py   (no arguments; input paths are the
constants below and point at local copies of the base dump and the patch kit; the first
docstring line is copied into the JSON as its description).  Provenance analysis of the
GWX exe, not needed for matching or relinking.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from vcdiff import decode  # noqa: E402

VANILLA = r'E:\SH3\vanilla\sh3.exe.vanilla'
GWX = r'E:\SH3\GWX\sh3.exe'
NOSF_BASE = os.environ.get('SH3_NOSF_EXE', '')   # local unprotected 1.4b sh3.exe (set env var)
KIT_DELTA = os.environ.get('SH3_V16B1_NOSF', '')  # local V16B1 patch kit tool\V16B1_NOSF delta (set env var)
OUT = r'E:\SH3\re\patches\sh3exe_layers.json'

REGIONS = [  # file offset ranges (raw == RVA in this layout)
    (0x000000, 0x001000, 'headers'),
    (0x001000, 0x11cf8a, '.text (vanilla code)'),
    (0x11cf8a, 0x11d000, '.text slack'),
    (0x11d000, 0x11da74, '.rdata IAT'),
    (0x11da74, 0x13a0fe, '.rdata'),
    (0x13a0fe, 0x13b000, '.rdata slack'),
    (0x13b000, 0x144000, '.data'),
    (0x144000, 0x145000, '.rsrc'),
    (0x145000, 0x14e000, '.pcode (added)'),
    (0x14e000, 0x150000, '.pconst (added; option switches/sliders at 0x14e074, 0x14ec00, 0x14ef00)'),
    (0x150000, 0x152000, '.pdata (added)'),
]


def region(off):
    for a, b, name in REGIONS:
        if a <= off < b:
            return name
    return '?'


def diff_runs(a, b, gap=4):
    n = max(len(a), len(b))
    a = a.ljust(n, b'\0')
    b = b.ljust(n, b'\0')
    runs = []
    for i in range(n):
        if a[i] != b[i]:
            if runs and i <= runs[-1][1] + gap:
                runs[-1][1] = i
            else:
                runs.append([i, i])
    return [{'offset': s, 'from': a[s:e + 1].hex(), 'to': b[s:e + 1].hex(), 'region': region(s)} for s, e in runs]


def apply(base, edits, size):
    out = bytearray(base.ljust(size, b'\0'))
    for e in edits:
        o = e['offset']
        frm, to = bytes.fromhex(e['from']), bytes.fromhex(e['to'])
        assert out[o:o + len(frm)] == frm, hex(o)
        out[o:o + len(to)] = to
    return bytes(out)


def main():
    van = open(VANILLA, 'rb').read()
    gwx = open(GWX, 'rb').read()
    hsie = decode(open(KIT_DELTA, 'rb').read(), open(NOSF_BASE, 'rb').read())
    l1 = diff_runs(van, hsie)
    l2 = diff_runs(hsie, gwx)
    assert apply(van, l1, len(hsie)) == hsie
    assert apply(hsie, l2, len(gwx)) == gwx
    out = {'description': __doc__.strip().splitlines()[0],
           'layer1_hsie_v16b1': l1, 'layer2_gwx_beyond_hsie': l2}
    with open(OUT, 'w') as f:
        json.dump(out, f, indent=1)
    for name, layer in (('layer 1 (H.sie V16B1)', l1), ('layer 2 (GWX beyond H.sie)', l2)):
        per = {}
        for e in layer:
            per.setdefault(e['region'], [0, 0])
            per[e['region']][0] += 1
            per[e['region']][1] += len(e['to']) // 2
        print('%s: %d runs' % (name, len(layer)))
        for k, (runs, nbytes) in per.items():
            print('   %-80s %4d runs %6d bytes' % (k, runs, nbytes))
    print('round trips OK: vanilla+L1 == H.sie V16B1 output, H.sie output+L2 == GWX')


if __name__ == '__main__':
    main()
