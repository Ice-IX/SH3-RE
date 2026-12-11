"""comdat_triage.py OBJROOT DUPS.txt: for each differing COMDAT, the set of terminal references of each copy
(calls / data refs, expanding the COMDAT functions of the same object recursively).  Prints SAME or DIFF."""
import sys, os, struct, re, collections
root, dups = sys.argv[1], sys.argv[2]
cache = {}
def load(p):
    if p in cache: return cache[p]
    b = open(p, 'rb').read()
    mach, nsec, _, symptr, nsym, opt, _ = struct.unpack_from('<HHIIIHH', b, 0)
    secs = [struct.unpack_from('<8sIIIIIIHHI', b, 20 + opt + 40 * i) for i in range(nsec)]
    strtab = symptr + 18 * nsym
    def sname(o):
        raw = b[o:o + 8]
        if raw[:4] == b'\0\0\0\0':
            off = struct.unpack_from('<I', raw, 4)[0]; e = b.index(b'\0', strtab + off); return b[strtab + off:e].decode('latin-1')
        return raw.rstrip(b'\0').decode('latin-1')
    syms = {}; defsec = {}; i = 0
    while i < nsym:
        o = symptr + 18 * i; val, secn, typ, cls, naux = struct.unpack_from('<IhHBB', b, o + 8); nm = sname(o); syms[i] = nm
        if secn > 0 and cls in (2, 3) and not nm.startswith('.') and not nm.startswith('$'): defsec.setdefault(nm, secn)
        i += 1 + naux
    refs = {}
    for nm, secn in defsec.items():
        name, vs, va, rs, rp, relp, lnp, nrel, nln, ch = secs[secn - 1]
        if not (ch & 0x20): continue
        rr = set()
        for r in range(nrel):
            a, si, ty = struct.unpack_from('<IIH', b, relp + 10 * r); rr.add(syms.get(si, '?'))
        refs[nm] = rr
    cache[p] = refs; return refs
modrefs = {}
def modload(m):
    if m in modrefs: return modrefs[m]
    d = {}
    for dp, dn, fn in os.walk(os.path.join(root, m)):
        for f in fn:
            if f.endswith('.obj'):
                for k, v in load(os.path.join(dp, f)).items(): d.setdefault(k, v)
    modrefs[m] = d; return d
IGN = ('??_7', '??_C', '__real@', '__xmm@', '__mask@', '??_R')
def terminal(p, nm):
    refs = dict(modload(os.path.normpath(os.path.relpath(p, root)).split(os.sep)[0])); refs.update(load(p)); seen = set(); out = set(); st = [nm]
    while st:
        n = st.pop()
        if n in seen: continue
        seen.add(n)
        for r in refs.get(n, ()):
            if r.startswith('$') or r.startswith('.') or r.startswith('__ehhandler') or r.startswith('__unwindfunclet') or r.startswith('__catch') or r.startswith('__ehfuncinfo') or r.startswith('__unwindtable') or r.startswith('__tryblocktable') or r.startswith('__CxxFrameHandler') or r in ('___security_cookie', '@__security_check_cookie@4', '__except_list'): continue
            if r.startswith(IGN): continue
            if r in refs: st.append(r)
            else: out.add(r)
        if n != nm and n in refs: out.add('(fn)' + n) if False else None
    return out
cur = None; groups = []
def flush():
    if not cur: return
    m, nm = cur
    sets = [frozenset(terminal(os.path.join(root, ps[0]), nm)) for ps in groups]
    print(('SAME' if len(set(sets)) == 1 else 'DIFF'), m, nm)
    if len(set(sets)) > 1:
        common = frozenset.intersection(*sets)
        for ps, s in zip(groups, sets): print('     %s: %s' % (ps[0], sorted(s - common)))
for line in open(dups):
    if not line.startswith('    '):
        flush(); m, nm = line.split(); cur = (m, nm); groups = []
    else:
        ps = line.split('obj  ', 1)[1].replace(' ...', '').split()
        groups.append(ps)
flush()
