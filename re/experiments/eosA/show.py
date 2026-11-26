r"""show.py KEY ORIGVA OURVA [OFFO [OFFN]] [--n N] [--out OUT]: both sides of a function pair, disassembled
with call / data targets named (the original by its annotations only, ours by the map), from OFF-N bytes
before the given offsets (default: the whole function, at most 0x400 bytes).  Triage helper of callargs.py
and datacmp.py.  Constants are shown by their bytes."""
import argparse
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import eoscommon as EC  # noqa: E402
from eoscommon import C  # noqa: E402


def dump(ck, side, va, lo, hi, nm):
    pe = side.pe
    for ins in EC.disasm(side, va, hi):
        if ins.address - va < lo:
            continue
        t = ''
        for m in re.finditer(r'0x[0-9a-f]{6,8}', ins.op_str):
            x = int(m.group(0), 16)
            if side.in_image(x):
                n = nm(x)
                if not pe.is_code(x):
                    b = pe.read(x, 8) or b''
                    n += ' =%s' % b.hex()
                    if len(b) >= 4:
                        n += ' (f %.6g)' % struct.unpack('<f', b[:4])[0]
                    if len(b) == 8:
                        n += ' (d %.10g)' % struct.unpack('<d', b)[0]
                t += '  ; ' + n
        print('  %08x +%04x  %-8s %s%s' % (ins.address, ins.address - va, ins.mnemonic, ins.op_str, t))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('key')
    ap.add_argument('ova')
    ap.add_argument('nva')
    ap.add_argument('offs', nargs='*')
    ap.add_argument('--n', type=lambda s: int(s, 0), default=0x40)
    ap.add_argument('--out', default=EC.OUT_DEFAULT)
    ap.add_argument('--sites', action='store_true', help='print the call sites as callargs.py sees them')
    a = ap.parse_args(argv)
    tmp = EC.Tmp()
    try:
        ck = EC.open_checker(a.key, a.out, tmp)
        ova, nva = int(a.ova, 16), int(a.nva, 16)
        st = ck.status.get(ova, '?')
        so = EC.orig_extent(ck, ova, st)
        sn = C.code_extent(ck.N, nva)
        offs = [int(x, 16) for x in a.offs]
        if a.sites:
            for label, side, va, size in (('original', ck.O, ova, so), ('ours', ck.N, nva, sn)):
                print('== %s call sites' % label)
                for s in EC.call_sites(side, EC.disasm(side, va, size), va, size, lambda i: None,
                                       EC.extent_fn(ck, side)):
                    print('  +%04x %-6s %-40s pend %3d pop %s clean %d this %s' % (
                        s['off'], s['kind'], (ck.oname if side is ck.O else ck.nname)(s['tgt'])[:40]
                        if s['kind'] == 'direct' else str(s['tgt'])[:40], s['pend'], s['pop'], s['clean'],
                        s.get('this', '')))
            return
        for label, side, va, size, nm, off in (('original', ck.O, ova, so, ck.oname, offs[0] if offs else None),
                                               ('ours', ck.N, nva, sn, ck.nname,
                                                offs[1] if len(offs) > 1 else (offs[0] if offs else None))):
            print('== %s %08x (%s, %#x bytes)' % (label, va, nm(va), size))
            if off is None:
                dump(ck, side, va, 0, min(size, 0x400), nm)
            else:
                dump(ck, side, va, max(0, off - a.n), min(size, off + 8), nm)
    finally:
        tmp.close()


if __name__ == '__main__':
    main(sys.argv[1:])
