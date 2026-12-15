"""Check tools/linkicf.py against a real relink and explore ICF survivors.

    python re/tools/icfcheck.py <build dir> <obj> [<obj> ...] --map <name.map>

  * Reads the code COMDATs of the given objects in link order (first definition of
    a COMDAT only), marks the ones the link discarded (link.log /VERBOSE
    "Discarded ... from <obj>") and runs linkicf.fold.
  * Library members' COMDATs (the CRT's) also take part in the sort. Their keys are
    read from the real link: link.exe runs under tools/dbghook.py, and the qsort array
    of the ICF pass (call site 0x449019) is dumped.
  * The model's fold groups and survivor positions are compared with the map file.

The same functions are importable: code_comdats(), real_icf_array(), check().
docs/link710-icf.md.  Relinking analysis; a library for icf_promote.py and the *_icf.py tools.
real_icf_array() re-runs link.exe (fixed path LINK) on the build's link.rsp under the debugger,
writing icfcheck.rsp / icfcheck.dll into the build directory.
"""
import argparse
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from coff import CoffObject  # noqa: E402
import dbghook  # noqa: E402
import linkicf  # noqa: E402

LINK = r'E:\tools\vc71\bin\link.exe'
ICF_QSORT = 0x449019          # call [qsort] in the ICF pass of link.exe 7.10.3077


def _secnames(c, path):
    """{section index: model name} (first external symbol, else first other symbol, else path#index)."""
    names = {}
    for sec in c.sections:
        ext = [x.name for x in c.symbols if x.secnum == sec.index and x.sclass == 2]
        oth = [x.name for x in c.symbols if x.secnum == sec.index and x.name != sec.name and x.sclass != 2]
        names[sec.index] = ext[0] if ext else (oth[0] if oth else '%s#%d' % (path, sec.index))
    return names


def object_sections(path):
    """Every section of an object as linkicf section dicts (name: the section's first external
    symbol, else its first other symbol), in object order; relocation targets defined in the
    object are named the same way, so the model can compare them structurally."""
    c = CoffObject.load(path)
    byidx = {s.index: s for s in c.symbols}
    names = _secnames(c, path)
    out = []
    for s in c.sections:
        rel = []
        for r in s.relocs:
            t = byidx[r.symidx]
            rel.append((r.offset, r.type, names[t.secnum] if t.secnum > 0 else t.name))
        out.append({'name': names[s.index], 'data': bytes(s.data), 'relocs': rel, 'kind': 'code',
                    'sec': s.name, 'chars': s.chars, 'comdat': s.is_comdat, 'code': bool(s.chars & 0x20),
                    'associative': s.is_comdat and s.comdat_sel == 5})
    return out


def code_comdats(path):
    """Code COMDAT sections of an object as linkicf section dicts, in object order."""
    return [s for s in object_sections(path) if s['comdat'] and s['code'] and not s['name'].startswith(path)]


def real_icf_array(builddir, rsp='link.rsp'):
    """[(size, relocation count) of every node] of the first sort of each ICF bucket
    (one array per bucket: '.text', then '.text$x'), from the real link."""
    calls = []
    bases = []

    def before(proc, ctx, addr):
        # breakpoint at the qsort call: read (base, num, width, cmp) off the stack and dump each node's key
        base, num, width, cmp = struct.unpack('<4I', proc.read(ctx.Esp, 16))
        if base in bases:
            return
        bases.append(base)
        arr = []
        for i in range(num):
            node = proc.u32(base + 4 * i)
            r = proc.u32(node + 0x20) if node else 0
            arr.append((proc.u32(r + 8) - proc.u32(r + 0x14), proc.u32(r + 0x24)) if r else None)
        calls.append(arr)
    lines = [l for l in open(os.path.join(builddir, rsp)).read().splitlines()
             if not l.startswith(('/OUT', '/MAP', '/VERBOSE'))]
    open(os.path.join(builddir, 'icfcheck.rsp'), 'w').write('\n'.join(lines + ['/OUT:icfcheck.dll']) + '\n')
    dbghook.run('"%s" @icfcheck.rsp' % LINK, builddir, {ICF_QSORT: before})
    return calls


BUCKETS = ('.text', '.text$x')     # .text$yc/.text$yd COMDATs are not sorted (not candidates)


def aux_sections(builddir, objs):
    """Every section of the objects by name (first definition), for structural comparison."""
    aux = {}
    for obj in objs:
        for s in object_sections(os.path.join(builddir, obj)):
            aux.setdefault(s['name'], s)
    return aux


def model_input(builddir, objs, extra):
    """extra: per bucket, the (size, relocs) keys of library members' COMDATs."""
    log = open(os.path.join(builddir, 'link.log'), errors='replace').read()
    secs = []
    for obj in objs:
        disc = set(re.findall(r'Discarded .*?\((\S+)\) from %s' % re.escape(obj), log))
        seen = {x['name'] for x in secs}
        for s in code_comdats(os.path.join(builddir, obj)):
            if s['name'] in seen:
                continue
            if s['name'] in disc:
                s['removed'] = True
            secs.append(s)
    # .text (functions) and .text$x (EH funclets) are two ICF buckets, processed in turn in
    # every outer pass; .text$yc/.text$yd (dynamic initializers/atexit) are not candidates
    secs = [s for s in secs if s.get('sec', '.text') in BUCKETS]
    for s in secs:
        s['bucket'] = s.get('sec', '.text')
    k = 0
    for b, ex in zip(BUCKETS, extra):
        for size, nrel in ex:
            k += 1
            secs.append({'name': '<lib %d>' % k, 'data': (k.to_bytes(4, 'little') * size)[:size], 'bucket': b,
                         'relocs': [(4 * j, 6, '<x%d_%d>' % (k, j)) for j in range(nrel)]})
    return secs


def mapaddr(path):
    """{symbol: va} of the .text (0001:) publics of a link map."""
    a = {}
    for line in open(path):
        m = re.match(r'\s*0001:([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8})', line)
        if m:
            a[m.group(2)] = int(m.group(3), 16)
    return a


def check(builddir, objs, mapname):
    """Return (mismatches, model fold map).  An empty mismatch list means the model
    reproduces every fold group and survivor position of the link."""
    real = real_icf_array(builddir)
    secs = model_input(builddir, objs, [])
    extra = []
    for b, arr in zip(BUCKETS, real + [[]] * (len(BUCKETS) - len(real))):
        mine = [(len(s['data']), len(s['relocs'])) for s in secs if s['bucket'] == b]
        if arr[:len(mine)] != mine:
            return [('array', 'object COMDAT keys differ from the link array (%s)' % b)], {}
        extra.append(arr[len(mine):])
    secs = model_input(builddir, objs, extra)
    m = linkicf.fold(secs, aux=aux_sections(builddir, objs))
    a = mapaddr(os.path.join(builddir, mapname))
    names = [s['name'] for s in secs if not s['name'].startswith('<lib') and s['bucket'] == '.text']
    removed = {s['name'] for s in secs if s.get('removed')}
    live = [n for n in names if n in a and m[n] == n and n not in removed]
    bad = []
    for n in names:
        if n not in a:
            continue
        sv = m[n]
        if a[n] != a.get(sv):
            bad.append((n, 'group', sv))
            continue
        i = names.index(sv)
        prev = [x for x in names[:i] if x in live and a[x] != a[sv]]
        nxt = [x for x in names[i + 1:] if x in live and a[x] != a[sv]]
        if (prev and a[prev[-1]] > a[sv]) or (nxt and a[nxt[0]] < a[sv]):
            bad.append((n, 'position', sv))
    return bad, m


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('builddir')
    ap.add_argument('objs', nargs='+')
    ap.add_argument('--map', required=True)
    a = ap.parse_args(argv)
    bad, m = check(a.builddir, a.objs, a.map)
    for b in bad:
        print('MISMATCH', b)
    groups = {}
    for k, v in m.items():
        if k != v and not k.startswith('<'):
            groups.setdefault(v, []).append(k)
    for v, ks in sorted(groups.items()):
        print('%s <- %s' % (v, ', '.join(ks)))
    print('model reproduces the link' if not bad else '%d mismatches' % len(bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
