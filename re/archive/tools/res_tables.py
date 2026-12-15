"""Emit C/C++ initialisers for a .data table of an original image (EnvSim / SH3Collisions
from-source links, docs/envsim.md "Sixth pass").

    python re/tools/res_tables.py IMAGE ADDR COUNT FORMAT [--per-line N]

FORMAT is a struct.unpack format without the byte-order prefix (e.g. "fff3f" = 3 floats
printed, then 3 floats) for one record; COUNT records are printed one per line as
`{a, b, c, ...},`.  Floats are printed in the shortest decimal form that rounds back to the same
float32 (checked through a double, as cl parses `1.5f`), with an `f` suffix; ints in decimal.
A record of one field is printed without braces, N per line (--per-line).
"""
import argparse
import re
import struct
import sys

import pefile


def shortest_float(v):
    """Shortest decimal literal that rounds to the same float32 as v (C spelling, '.0' added)."""
    bits = struct.pack('<f', v)
    if v != v:
        raise ValueError('NaN')
    for p in range(1, 18):
        s = '%.*g' % (p, v)
        if struct.pack('<f', float(s)) == bits:
            break
    if 'e' not in s and '.' not in s:
        s += '.0'
    if s.startswith('-0') and v == 0:
        s = '-0.0'
    return s + 'f'


def fmt_field(c, v):
    if c == 'f':
        return shortest_float(v)
    return str(v)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('image')
    ap.add_argument('addr')
    ap.add_argument('count', type=int)
    ap.add_argument('format')
    ap.add_argument('--per-line', type=int, default=8)
    a = ap.parse_args(argv)
    pe = pefile.PE(a.image, fast_load=True)
    va = int(a.addr, 16)
    st = struct.Struct('<' + a.format)
    data = pe.get_data(va - pe.OPTIONAL_HEADER.ImageBase, st.size * a.count)
    flat = []   # field type letters in order
    for n, c in re.findall(r'(\d*)([a-zA-Z?])', a.format):
        flat += [c] * int(n or 1)
    out = []
    for i in range(a.count):
        vals = st.unpack_from(data, i * st.size)
        fields = [fmt_field(c, v) for c, v in zip(flat, vals)]
        out.append(fields)
    if len(flat) == 1:
        for i in range(0, len(out), a.per_line):
            sys.stdout.write('    ' + ', '.join(f[0] for f in out[i:i + a.per_line]) + ',\n')
    else:
        for f in out:
            sys.stdout.write('    {' + ', '.join(f) + '},\n')


if __name__ == '__main__':
    main()
