r"""objcmp.py A_OUT B_OUT: compare two build_cp.py outputs (package N1, docs/community-patches/N1.md).

  * every object of OUT\tus_cp (the CP_ENABLED compile of the member TUs and the community-patch TUs) by its
    SHA-256 without the COFF timestamp (build_cp.coffhash): the TUs whose code / data changed;
  * the two sh3.exe images section by section (raw bytes; the PE headers only as their fields: the link
    timestamp and the checksum are ignored), and the map symbols at a different address.
"""
import os
import struct
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
import build_cp  # noqa: E402


def objs(out):
    root = os.path.join(out, 'tus_cp')
    res = {}
    for d, _, fs in os.walk(root):
        for f in fs:
            if f.endswith('.obj'):
                p = os.path.join(d, f)
                res[os.path.relpath(p, root)] = objkey(p)
    return res


def objkey(path):
    """The object without .debug$ sections (they hold the object's own path) and its timestamp: section
    names, flags, data, relocations (by symbol name) and the symbol names / sections / classes."""
    from coff import CoffObject
    o = CoffObject.load(path)
    names = {s.index: s.name for s in o.symbols}
    secs = []
    for s in o.sections:
        if s.name.startswith('.debug$'):
            continue
        secs.append((s.name, s.chars, bytes(s.data), s.size, s.comdat_sel,
                     tuple((r.offset, names.get(r.symidx), r.type) for r in s.relocs)))
    syms = tuple((s.name, s.secnum, s.sclass, s.value) for s in o.symbols if not s.name.startswith('.debug$'))
    return hash((tuple(secs), syms))


def sections(exe):
    d = open(exe, 'rb').read()
    lfanew = struct.unpack_from('<I', d, 0x3c)[0]
    nsec, opt = struct.unpack_from('<H12xH', d, lfanew + 6)
    out = {}
    for i in range(nsec):
        name, vs, va, rs, raw = struct.unpack_from('<8sIIII', d, lfanew + 24 + opt + 40 * i)
        out[name.rstrip(b'\0').decode()] = (va, vs, d[raw:raw + rs])
    dirs = [struct.unpack_from('<II', d, lfanew + 24 + 96 + 8 * k) for k in range(16)]
    return out, dirs


def main(a, b):
    oa, ob = objs(a), objs(b)
    for k in sorted(set(oa) | set(ob)):
        if oa.get(k) != ob.get(k):
            print('object %-70s %s' % (k, 'only in A' if k not in ob else 'only in B' if k not in oa else 'differs'))
    sa, da = sections(os.path.join(a, 'sh3.exe'))
    sb, db = sections(os.path.join(b, 'sh3.exe'))
    for n in sorted(set(sa) | set(sb)):
        x, y = sa.get(n), sb.get(n)
        if x is None or y is None:
            print('section %s only in %s' % (n, 'A' if y is None else 'B'))
            continue
        nd = sum(1 for i in range(min(len(x[2]), len(y[2]))) if x[2][i] != y[2][i])
        first = next((i for i in range(min(len(x[2]), len(y[2]))) if x[2][i] != y[2][i]), None)
        print('section %-8s VA %#x/%#x vsize %#x/%#x raw %#x/%#x: %d bytes differ%s' %
              (n, x[0], y[0], x[1], y[1], len(x[2]), len(y[2]), nd,
               ' (first at +%#x)' % first if first is not None else ''))
    for k in range(16):
        if da[k] != db[k]:
            print('data directory %d: %#x+%#x -> %#x+%#x' % (k, da[k][0], da[k][1], db[k][0], db[k][1]))
    ma = build_cp.read_map(os.path.join(a, 'sh3.map'))
    mb = build_cp.read_map(os.path.join(b, 'sh3.map'))
    moved = [(n, ma[n][0], mb[n][0]) for n in ma if n in mb and ma[n][0] != mb[n][0]]
    print('map: %d symbols only in A, %d only in B, %d at a different address' %
          (len(set(ma) - set(mb)), len(set(mb) - set(ma)), len(moved)))
    for n in sorted(set(mb) - set(ma))[:20]:
        print('  new %s %#x' % (n, mb[n][0]))
    for n, x, y in sorted(moved, key=lambda t: t[1])[:40]:
        print('  moved %s %#x -> %#x' % (n, x, y))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
