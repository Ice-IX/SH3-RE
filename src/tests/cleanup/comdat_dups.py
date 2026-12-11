"""COMDAT functions defined in more than one object of one image with different bodies.
usage: comdat_dups.py OBJROOT [--module M] [--show NAME]
Bodies are compared with each relocation field replaced by its target symbol's name."""
import sys, os, struct, hashlib, collections

def parse(path):
    b = open(path, 'rb').read()
    mach, nsec, _, symptr, nsym, opt, _ = struct.unpack_from('<HHIIIHH', b, 0)
    if mach != 0x14c:
        return {}
    secs = []
    for i in range(nsec):
        name, vs, va, rs, rp, relp, lnp, nrel, nln, ch = struct.unpack_from('<8sIIIIIIHHI', b, 20 + opt + 40 * i)
        secs.append((rs, rp, relp, nrel, ch))
    strtab = symptr + 18 * nsym
    def sname(o):
        raw = b[o:o + 8]
        if raw[:4] == b'\0\0\0\0':
            off = struct.unpack_from('<I', raw, 4)[0]
            e = b.index(b'\0', strtab + off)
            return b[strtab + off:e].decode('latin-1')
        return raw.rstrip(b'\0').decode('latin-1')
    syms = {}
    i = 0
    comdat_sym = {}   # section index -> symbol name (first external symbol defined in a COMDAT section)
    sel = {}
    while i < nsym:
        o = symptr + 18 * i
        val, secn, typ, cls, naux = struct.unpack_from('<IhHBB', b, o + 8)
        nm = sname(o)
        syms[i] = nm
        if cls == 3 and naux and secn > 0 and val == 0 and nm.startswith('.'):
            a = o + 18
            sel[secn] = b[a + 14]
        if cls == 2 and secn > 0 and secn not in comdat_sym and (secs[secn - 1][4] & 0x1000) and (secs[secn - 1][4] & 0x20):
            comdat_sym[secn] = nm
        i += 1 + naux
    out = {}
    for secn, nm in comdat_sym.items():
        rs, rp, relp, nrel, ch = secs[secn - 1]
        body = bytearray(b[rp:rp + rs])
        tags = []
        for r in range(nrel):
            va, si, ty = struct.unpack_from('<IIH', b, relp + 10 * r)
            body[va:va + 4] = b'\0\0\0\0'
            tags.append('%x:%s' % (va, syms.get(si, '?')))
        h = hashlib.sha1(bytes(body) + '|'.join(tags).encode()).hexdigest()[:12]
        out[nm] = (h, rs, sel.get(secn))
    return out

def main():
    root = sys.argv[1]
    mod = None; show = None
    if '--module' in sys.argv: mod = sys.argv[sys.argv.index('--module') + 1]
    if '--show' in sys.argv: show = sys.argv[sys.argv.index('--show') + 1]
    for m in sorted(os.listdir(root)):
        if mod and m != mod: continue
        defs = collections.defaultdict(list)
        for dp, dn, fn in os.walk(os.path.join(root, m)):
            for f in fn:
                if f.endswith('.obj'):
                    p = os.path.join(dp, f)
                    for nm, v in parse(p).items():
                        defs[nm].append((v, os.path.relpath(p, root)))
        for nm in sorted(defs):
            bodies = {v[0] for v, _ in defs[nm]}
            if len(bodies) > 1 and (not show or show == nm):
                groups = collections.defaultdict(list)
                for v, p in defs[nm]:
                    groups[v].append(p)
                print('%s %s' % (m, nm))
                for v, ps in groups.items():
                    print('    %s size %d sel %s: %d obj  %s' % (v[0], v[1], v[2], len(ps), ' '.join(ps[:4]) + (' ...' if len(ps) > 4 else '')))

main()
