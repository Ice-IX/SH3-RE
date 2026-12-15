"""Kernel.dll lib-mode ICF model from a real-link dump (kernel_icfdump.py).

Builds linkicf input in the real array order: d3dx9.lib members with their real contents,
every other node (K.fillers, CRT, the LTCG 'CIL module', ...) as an opaque node of its key.
"""
import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from coff import CoffObject
import libsyms
import linkicf

D3DX_LIB = r'E:\tools\dxsdk_2003\Lib\d3dx9.lib'
ORIG = r'E:\SH3\GWX\Kernel.dll'

_members = None


def members():
    global _members
    if _members is None:
        _members = {}
        for n, body in libsyms.members(D3DX_LIB):
            _members[n] = CoffObject.parse(body)
    return _members


def secs_of(mod, c):
    """{comdat symbol name: section dict} of a member; reloc targets named."""
    out = {}
    names = {}
    for sec in c.sections:
        syms = [x for x in c.symbols if x.secnum == sec.index and x.name != sec.name]
        ext = [x.name for x in syms if x.sclass == 2]
        names[sec.index] = ext[0] if ext else (mod + '|' + syms[0].name if syms else '%s#%d' % (mod, sec.index))
    byidx = {s.index: s for s in c.symbols}
    for sec in c.sections:
        rel = []
        for r in sec.relocs:
            t = byidx[r.symidx]
            if t.secnum > 0:
                tn = names[t.secnum]
            else:
                tn = t.name
            rel.append((r.offset, r.type, tn, t.value if t.secnum > 0 else 0))
        d = {'name': names[sec.index], 'data': bytes(sec.data), 'relocs': rel, 'sec': sec.name,
             'chars': sec.chars, 'comdat': sec.is_comdat, 'associative': sec.is_comdat and sec.comdat_sel == 5}
        for x in c.symbols:
            if x.secnum == sec.index and x.name != sec.name:
                out.setdefault(x.name, d)
        out.setdefault(names[sec.index], d)
    return out


def build(sorts, removed_names=None, edit=None):
    """sorts: icfdump json.  Returns (sections for linkicf, aux, info by node id)."""
    mem = members()
    cache = {}
    info = {}
    secs = []
    aux = {}
    arrays = [sorts[0]['before']] + [s['before'] for s in sorts if len(s['before']) != len(sorts[0]['before'])][:1]
    buckets = ['.text', '.text$x']
    for b, arr in zip(buckets, arrays):
        for p, name, mod, size, nrel in arr:
            nid = 'n%x' % p
            base = mod.replace('/', '\\')
            d = None
            if base.startswith('obj\\i386\\') and base in mem:
                if base not in cache:
                    cache[base] = secs_of(base, mem[base])
                    for s in cache[base].values():
                        aux.setdefault(s['name'], s)
                d = cache[base].get(name)
                if d is not None and (len(d['data']) != size or len(d['relocs']) != nrel):
                    d = None
            if d is None:
                sec = {'name': nid, 'data': (p.to_bytes(4, 'little') * (size // 4 + 1))[:size],
                       'relocs': [(4 * j, 6, '<x%x_%d>' % (p, j)) for j in range(nrel)], 'bucket': b}
                opaque = True
            else:
                sec = {'name': nid, 'data': d['data'], 'bucket': b, 'chars': d['chars'],
                       'relocs': [(o, t, tn) for o, t, tn, v in d['relocs']]}
                opaque = False
            info[nid] = {'name': name, 'mod': mod, 'size': size, 'nrel': nrel, 'opaque': opaque,
                         'relocs_full': d['relocs'] if d else None, 'symname': d['name'] if d else None}
            secs.append(sec)
    # targets: map a member section name to the candidate node id holding it
    symto = {}
    for nid, i in info.items():
        if i['symname']:
            symto.setdefault(i['symname'], nid)
            symto.setdefault(i['name'], nid)
    for s in secs:
        s['relocs'] = [(o, t, symto.get(tn, tn)) for o, t, tn in s['relocs']]
    for n, s in list(aux.items()):
        aux[n] = dict(s, relocs=[(o, t, symto.get(tn, tn)) for o, t, tn, v in s['relocs']])
    if removed_names is not None:
        for s in secs:
            i = info[s['name']]
            if (os.path.basename(i['mod']), i['name']) in removed_names or ('*', i['name']) in removed_names:
                s['removed'] = True
    return secs, aux, info


def removed_from_log(path):
    """{(object basename or '*' for LTCG code, symbol)} discarded by /OPT:REF per a /VERBOSE link log."""
    rem = set()
    for line in open(path, errors='replace'):
        m = re.match(r'\s+Discarded (?:".*" \((\S+)\)|(\S+)) from (.*)$', line)
        if m:
            n = m.group(1) or m.group(2)
            src = m.group(3).strip()
            mm = re.match(r'.*\((.*)\)$', src)
            if mm:
                rem.add((os.path.basename(mm.group(1)), n))
            else:
                rem.add(('*', n))     # LTCG objects (CIL module)
    return rem


def groups(fold, secs):
    g = {}
    for s in secs:
        if s.get('removed'):
            continue
        g.setdefault(fold[s['name']], []).append(s['name'])
    return {k: v for k, v in g.items() if len(v) > 1}
