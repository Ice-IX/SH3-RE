"""fullarray_report.py OUT [--json]: read a fullarray.py link and attribute its differences from sh3.exe.

Prints / writes OUT/report.json:
  sections   original vs linked size of every section group
  members    per member: span of each group in both images, and for .text the function-level account
             (size differences of functions at their original place, copies the original does not keep
             here, original functions this object did not place, original bytes no report covers)
  groups     every /OPT:ICF group of the link: survivor, and whether the original keeps that copy
  filler     the names no object defines (data the source lacks, functions under another name)
and OUT/checklist.md (per object, what keeps it from linking whole as in sh3.exe).  --json was meant to write the
report too; the code currently ignores the flag (report.json and the console summary are always
produced).  Function sizes/status come from re/progress (sh3match reports).
Pipeline role: from-source link analysis.  docs/sh3exe-link.md (fableL1).
"""
import bisect
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from coff import CoffObject  # noqa: E402
import coff  # noqa: E402

PROGRESS = os.path.join(os.path.dirname(HERE), 'progress', 'sh3exe')
GROUPS = ['.text', '.text$x', '.text$yc', '.text$yd', '.rdata', '.xdata$x', '.CRT$XCU', '.data', '.bss']
# per-member spans come from the map's symbols: groups whose contributions carry no symbol are left out
SPAN_GROUPS = ['.text', '.text$x', '.text$yc', '.text$yd', '.rdata', '.data', '.bss']


def parse_map(path):
    """([(group name, va, length)], [(va, name, member, is_func)]) of a link 7.10 map."""
    import pefile
    exe = os.path.splitext(path)[0] + '.vanilla'
    pe = pefile.PE(exe, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    segva = {i + 1: base + s.VirtualAddress for i, s in enumerate(pe.sections)}
    groups, syms = [], []
    for line in open(path, encoding='latin1'):
        p = line.split()
        if len(p) >= 4 and re.match(r'^[0-9a-f]{4}:[0-9a-f]{8}$', p[0]):
            seg, off = int(p[0][:4], 16), int(p[0][5:], 16)
            if p[1].endswith('H') and re.match(r'^[0-9a-f]{8}H$', p[1]):
                groups.append((p[2], segva.get(seg, 0) + off, int(p[1][:-1], 16)))
                continue
            if seg == 0 or seg not in segva:
                continue
            lo = p[-1]
            member = lo.split(':')[0] if ':' in lo else 'E.' + os.path.splitext(lo)[0]
            syms.append((int(p[2], 16), p[1], member, 'f' in p[3:-1]))
    return groups, syms


def parse_log(path):
    """ICF groups [(survivor name, survivor member, [(name, member)])] and import load order."""
    log = open(path, encoding='latin1').read().splitlines()
    pat = re.compile(r'\((\S+)\) from (\S+?)(?:\.lib)?\((\S+)\)\s*$')
    pat2 = re.compile(r"^\s*'(\S+)' from (\S+)\s*$")

    def ent(line):
        # (symbol, member) of one "X from lib(member)" / "X from obj" log line
        m = pat.search(line)
        if m:
            return m.group(1), m.group(2)
        m = re.search(r'\((\S+)\) from (\S+)\.obj\s*$', line)
        if m:
            return m.group(1), 'E.' + os.path.basename(m.group(2))
        m = re.search(r'^\s*(\S+) from (\S+?)\.lib\((\S+)\)\s*$', line)
        if m:
            return m.group(1), m.group(2)
        m = re.search(r'^\s*(\S+) from (\S+)\.obj\s*$', line)
        if m:
            return m.group(1), 'E.' + os.path.basename(m.group(2))
        return line.strip(), '?'
    groups = []
    for i, line in enumerate(log):
        if 'Selected symbol' in line:
            sel, rep, j = ent(log[i + 1]), [], i + 3
            while j < len(log) and log[j].strip() and 'Selected symbol' not in log[j]:
                rep.append(ent(log[j]))
                j += 1
            groups.append((sel[0], sel[1], rep))
    loads = []
    for i, line in enumerate(log):
        m = re.search(r'Found .*\((__imp_\S+|\S+)\)\s*$', line)
        if m:
            for j in range(i + 1, min(i + 5, len(log))):
                m2 = re.search(r'Loaded (\S+)\((\S+\.(?:dll|DLL|drv|DRV))\)', log[j])
                if m2:
                    loads.append((m2.group(2), m.group(1)))
                    break
                if 'Found' in log[j]:
                    break
    discarded = []
    for line in log:
        if line.startswith('    Discarded '):
            discarded.append(ent(line[len('    Discarded '):]))
    return groups, loads, discarded


def load_reports():
    """({tu json path stem (lower): {symbol: (addr, size, status)}}, {symbol: addr}, {addr: (size, status, symbol)})."""
    by_tu, glob_sym, by_addr = {}, {}, {}
    for p in glob.glob(os.path.join(PROGRESS, '**', '*.json'), recursive=True):
        try:
            rep = json.load(open(p))
        except (ValueError, OSError):
            continue
        key = os.path.splitext(os.path.relpath(p, PROGRESS))[0].replace(os.sep, '/').lower()
        d = by_tu.setdefault(key, {})
        for r in rep.get('functions', []):
            if not (r.get('symbol') and r.get('address')):
                continue
            a = int(r['address'], 16)
            d[r['symbol']] = (a, r.get('size') or 0, r.get('status'))
            glob_sym.setdefault(r['symbol'], a)
            old = by_addr.get(a)
            if old is None or (old[1] != 'MATCH' and r.get('status') == 'MATCH') or (r.get('size') or 0) > old[0]:
                by_addr[a] = (r.get('size') or 0, r.get('status'), r['symbol'])
    return by_tu, glob_sym, by_addr


def obj_funcs(path):
    """{symbol: (size, n relocs, is comdat, selection)} of an object's code symbols, and {section group: bytes}."""
    o = CoffObject.load(path)
    out = {}
    for sec in o.sections:
        if not (sec.chars & 0x20) or not sec.data:
            continue
        here = sorted((s.value, s.name) for s in o.symbols if s.secnum == sec.index and s.name != sec.name
                      and s.sclass in (coff.SYM_CLASS_EXTERNAL, coff.SYM_CLASS_STATIC) and not s.name.startswith('$'))
        for k, (v, nm) in enumerate(here):
            end = here[k + 1][0] if k + 1 < len(here) else len(sec.data)
            out[nm] = (end - v, len(sec.relocs), sec.is_comdat, sec.comdat_sel if sec.is_comdat else 0, sec.name)
    return out


def checklist(out, order, res, by_tu, own_of):
    """OUT/checklist.md: per object, what keeps it from linking whole as in sh3.exe (one table row each)."""
    try:
        ia = json.load(open(os.path.join(out, 'iat.json')))
    except OSError:
        ia = {}
    un = json.load(open(os.path.join(out, 'unresolved.json'))) if os.path.exists(os.path.join(out, 'unresolved.json')) else {}
    alias_by = {}
    for sym, who in un.get('referenced_in', {}).items():
        kind = 'alias' if sym in un.get('alias', {}) else ('undefined' if sym in un.get('absolute', {}) else 'unknown')
        for w in who:
            alias_by.setdefault(w, {}).setdefault(kind, []).append(sym)
    lacking = res['filler']['absolute_by_owner']
    renamed = {r[0] for r in un.get('renamed', [])}
    rows, clean, races = [], [], 0
    for m in order:
        R = res['members'][m]
        T = R['text']
        st = [v[2] for v in own_of[m].values()]
        nd = sum(1 for x in st if x != 'MATCH')
        cells = []
        if nd:
            sd = T['size_diff']
            cells.append('%d non-MATCH fn%s' % (nd, ' (%d of another size, %+d bytes)' % (
                len(sd), sum(x['linked'] - x['orig'] for x in sd)) if sd else ''))
        if T['order_breaks']:
            cells.append('order: %d breaks' % T['order_breaks'])
        first = [x for x in T['kept_here_orig_elsewhere'] if not x['fold_survivor']]
        if first:
            cells.append('defines first what sh3.exe keeps elsewhere: ' + ', '.join('`%s` (%s)' % (x['name'], (x['orig_member'] or '?').split('_')[-1]) for x in first[:3]) + (' ..' if len(first) > 3 else ''))
        unrep = [x for x in T['kept_here_unreported'] if not x['fold_survivor']]
        if unrep:
            cells.append('live code sh3.exe does not have here: %d fn, %d bytes (`%s`%s)' % (
                len(unrep), sum(x['size'] for x in unrep), unrep[0]['name'][:60], ' ..' if len(unrep) > 1 else ''))
        if T['orig_here_selected_elsewhere']:
            v = T['orig_here_selected_elsewhere']
            cells.append('an earlier object defines: ' + ', '.join('`%s` (%s)' % (x['name'][:60], x['linked_in'].split('_')[-1]) for x in v[:3]) + (' ..' if len(v) > 3 else ''))
        if T['orig_here_discarded']:
            v = T['orig_here_discarded']
            cells.append('nothing references: ' + ', '.join('`%s`' % x['name'][:60] for x in v[:3]))
        if T['orig_here_absent']:
            v = T['orig_here_absent']
            cells.append('not placed: ' + ', '.join('`%s`' % x['name'][:60] for x in v[:3]))
        if T['uncovered']:
            cells.append('original code without a report: %d bytes' % sum(n for a, n in T['uncovered']))
        races += len([x for x in T['kept_here_orig_elsewhere'] if x['fold_survivor']]) + len(T['orig_here_folded_elsewhere'])
        d = res.get('data', {}).get(m, {})
        # below 8 bytes the difference is the range's alignment padding
        dd = ['%s %+d' % (g, v['object'] - v['orig']) for g, v in d.items() if abs(v['object'] - v['orig']) >= 8]
        if dd:
            cells.append('data: ' + ', '.join(dd))
        if m in lacking:
            cells.append('%d globals of its range defined by no object' % len(lacking[m]))
        for g in ('.text$x', '.text$yc', '.text$yd'):
            sp = R['spans'].get(g)
            if sp and sp['delta']:
                cells.append('%s %+d' % (g, sp['delta']))
        ab = alias_by.get(m, {})
        if ab.get('alias'):
            cells.append('calls by another name: %d (`%s`%s)' % (len(ab['alias']), ab['alias'][0][:50], ' ..' if len(ab['alias']) > 1 else ''))
        if ab.get('undefined') or ab.get('unknown'):
            cells.append('references %d names no object defines' % (len(ab.get('undefined', [])) + len(ab.get('unknown', []))))
        if m in renamed:
            cells.append('redefines a name of an earlier object (LNK2005)')
        mv = ia.get('moved', {}).get(m)
        if mv:
            cells.append('imports: %d first referenced at another point (`%s`%s)' % (len(mv), mv[0][0].split('!')[-1][:40], ' ..' if len(mv) > 1 else ''))
        pe = ia.get('phantoms_only_linked', {}).get(m)
        if pe:
            cells.append('imports: %d discarded-code references sh3.exe does not have' % len(pe))
        if m in ia.get('new_crt_names', {}):
            cells.append('new CRT name: ' + ' '.join(x[6:] for x in ia['new_crt_names'][m]))
        if cells:
            rows.append('| `%s` | %s |' % (m, '; '.join(cells)))
        else:
            clean.append(m)
    with open(os.path.join(out, 'checklist.md'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('| object | what differs from sh3.exe when it is linked whole |\n|---|---|\n')
        f.write('\n'.join(rows) + '\n\n')
        f.write('No finding of its own (%d): %s\n' % (len(clean), ', '.join('`%s`' % c for c in clean)))
    print('== checklist: %d objects with findings, %d without; %d fold-survivor differences (array-level, not listed per object)'
          % (len(rows), len(clean), races))
    res['clean'] = clean


_FK = {}


def funcs_key(path, name):
    """(relocation count, size) of a function's section: link's ICF sort key."""
    if not path:
        return None
    if path not in _FK:
        _FK[path] = obj_funcs(path)
    f = _FK[path].get(name)
    return [f[1], f[0]] if f else None


def main(argv):
    out = os.path.abspath(argv[0])
    orig = json.load(open(os.path.join(out, 'orig.json')))
    members = json.load(open(os.path.join(out, 'members.json')))
    order = [m['member'] for m in members]
    objpath = {m['member']: m['obj'] for m in members}
    groups, syms = parse_map(os.path.join(out, 'sh3.exe.map'))
    icf, loads, discarded = parse_log(os.path.join(out, 'link.log'))
    by_tu, glob_sym, by_addr = load_reports()
    rng = orig['ranges']
    res = {}

    # ---- sections
    ours = {}
    for name, va, ln in groups:
        ours.setdefault(name, [va, 0])
        ours[name][1] += ln
    res['sections'] = []
    print('== section groups (original / linked / delta)')
    for g in GROUPS:
        a, b = orig['sections'][g]
        o = ours.get(g, [0, 0])
        res['sections'].append({'group': g, 'orig': b - a, 'linked': o[1], 'delta': o[1] - (b - a)})
        print('  %-10s %8d %8d %+7d' % (g, b - a, o[1], o[1] - (b - a)))
    import pefile
    for tag, p in (('orig', orig['image']), ('linked', os.path.join(out, 'sh3.exe.vanilla'))):
        pe = pefile.PE(p, fast_load=True)
        print('  %-6s file %d: %s' % (tag, os.path.getsize(p), ' '.join(
            '%s %#x' % (s.Name.rstrip(b'\0').decode(), s.Misc_VirtualSize) for s in pe.sections)))
    res['file_delta'] = os.path.getsize(os.path.join(out, 'sh3.exe.vanilla')) - os.path.getsize(orig['image'])

    # ---- our spans per member and group
    gb = sorted((va, va + ln, name) for name, va, ln in groups if ln)

    def group_of(va):
        for a, b, name in gb:
            if a <= va < b:
                return name
        return None
    replaced = set()
    for s_, sm_, rep_ in icf:
        for nm, m in rep_:
            replaced.add((nm, m))
    addr_of = {}
    for va, name, member, isf in syms:
        addr_of.setdefault((name, member), va)
    survivor_at = {}
    for s_, sm_, rep_ in icf:
        va = addr_of.get((s_, sm_))
        if va is not None:
            survivor_at[va] = (sm_, s_)
    first = {}
    for va, name, member, isf in syms:
        g = group_of(va)
        if g in GROUPS and member in rng and not (va in survivor_at and survivor_at[va][0] != member):
            k = (g, member)
            if k not in first or va < first[k]:
                first[k] = va
    span = {}
    for g in GROUPS:
        if g not in ours:
            continue
        starts = sorted((va, m) for (gg, m), va in first.items() if gg == g)
        # library contributions between the game objects (import thunks are emitted where their member is
        # loaded: behind the last object of G, A and B; CRT / ATL members) end the object before them
        lib = sorted(v for v, n, mm, f in syms if mm not in rng and group_of(v) == g
                     and not (v in survivor_at and survivor_at[v][0] in rng))
        for k, (va, m) in enumerate(starts):
            end = starts[k + 1][0] if k + 1 < len(starts) else ours[g][0] + ours[g][1]
            i_ = bisect.bisect_right(lib, va)
            if i_ < len(lib) and lib[i_] < end:
                end = lib[i_]
            span[(g, m)] = (va, end)
    # ---- placed code: {member: {va: [names]}}; an address a fold group's survivor holds is its member's only
    addr_of = {}
    for va, name, member, isf in syms:
        addr_of.setdefault((name, member), va)
    survivor_at = {}
    for s_, sm_, rep_ in icf:
        va = addr_of.get((s_, sm_))
        if va is not None:
            survivor_at[va] = (sm_, s_)
    placed = {}
    for va, name, member, isf in syms:
        if member not in rng or group_of(va) != '.text':
            continue
        if va in survivor_at and survivor_at[va][0] != member:
            continue
        placed.setdefault(member, {}).setdefault(va, []).append(name)
    placed_any = {}
    for va, name, member, isf in syms:
        placed_any.setdefault(name, []).append((va, member))
    folded_into = {}      # (name, member) -> survivor member
    for s_, sm_, rep_ in icf:
        for nm, m in rep_:
            folded_into[(nm, m)] = (sm_, s_)
    disc = set(discarded)
    names_at = {}
    for tu, d in by_tu.items():
        for nm, (a, sz, st) in d.items():
            names_at.setdefault(a, set()).add(nm)

    def owner(a):
        for m in order:
            for lo, hi in rng[m].get('.text', []):
                if lo <= a < hi:
                    return m
        return None
    own_of = {}
    for m in order:
        cpp = orig['cpp'][m]
        key = os.path.splitext(cpp.replace('\\', '/').split('silenthunter_root/')[-1])[0].lower()
        own_of[m] = by_tu.get(key, {})

    def home(name, m):
        """The original address of `name` if the original keeps that code inside member m's range."""
        for a in (own_of[m].get(name, (None,))[0], glob_sym.get(name)):
            if a is not None and owner(a) == m:
                return a
        if name.startswith('??_E'):
            return home('??_G' + name[4:], m)
        return None

    def anywhere(name, m):
        a = own_of[m].get(name, (None,))[0]
        if a is None:
            a = glob_sym.get(name)
        if a is None and name.startswith('??_E'):
            return anywhere('??_G' + name[4:], m)
        return a
    starts = set(by_addr)
    try:
        with open(os.path.join(os.path.dirname(HERE), 'analysis', 'sh3exe', 'functions.jsonl')) as f:
            for line in f:
                r_ = json.loads(line)
                if not r_.get('external') and not r_.get('thunk'):
                    starts.add(int(r_['entry'], 16))
    except OSError:
        pass
    starts = sorted(starts)
    from image import Image
    oimg = Image(orig['image'])

    def orig_size(a):
        """Size of the original function at a: up to the next known function start, less the int3 padding."""
        k = bisect.bisect_right(addrs, a)      # report addresses only: the Ghidra export has starts inside functions
        end = addrs[k] if k < len(addrs) else a
        hi = owner(a)
        for lo_, hi_ in rng[hi]['.text'] if hi else []:
            if lo_ <= a < hi_:
                end = min(end, hi_)
        data = oimg.read(a, end - a)
        n = len(data)
        while n and data[n - 1] == 0xCC:
            n -= 1
        return n
    addrs = sorted(by_addr)
    cats = ['size_diff', 'kept_here_orig_elsewhere', 'kept_here_unreported', 'orig_here_folded_elsewhere',
            'orig_here_selected_elsewhere', 'orig_here_discarded', 'orig_here_absent', 'uncovered']
    tot = dict.fromkeys(cats, 0)
    res['members'] = {}
    addrs = sorted(by_addr)
    for m in order:
        own = own_of[m]
        funcs = obj_funcs(objpath[m]) if objpath.get(m) else {}
        R = {'spans': {}, 'text': {}}
        for g in SPAN_GROUPS:
            o = sum(b - a for a, b in rng[m].get(g, []))
            sp = span.get((g, m))
            l = sp[1] - sp[0] if sp else 0
            if o or l:
                R['spans'][g] = {'orig': o, 'linked': l, 'delta': l - o}
        here = []
        for lo, hi in rng[m].get('.text', []):
            i_ = bisect.bisect_left(addrs, lo)
            while i_ < len(addrs) and addrs[i_] < hi:
                here.append(addrs[i_])
                i_ += 1
        matched, T = {}, {c: [] for c in cats}
        order_pairs = []
        for va in sorted(placed.get(m, {})):
            nms = placed[m][va]
            if va in survivor_at:
                nms = [survivor_at[va][1]] + [n for n in nms if n != survivor_at[va][1]]
            szs = [funcs[n][0] for n in nms if n in funcs and funcs[n][4] == '.text']
            if not szs:
                continue
            size = szs[0]
            a = next((h for h in (home(n, m) for n in nms) if h is not None and h not in matched), None)
            if a is not None:
                matched[a] = va
                order_pairs.append((va, a))
                osz = by_addr[a][0] if by_addr[a][1] == 'MATCH' else orig_size(a)
                if osz and size != osz:
                    T['size_diff'].append({'name': nms[0], 'orig_va': '%#x' % a, 'orig': osz, 'linked': size,
                                           'status': by_addr[a][1]})
                continue
            el = next((x for x in (anywhere(n, m) for n in nms) if x is not None), None)
            if el is not None:
                T['kept_here_orig_elsewhere'].append({'name': nms[0], 'size': size, 'orig_va': '%#x' % el,
                                                      'orig_member': owner(el), 'fold_survivor': va in survivor_at})
            else:
                T['kept_here_unreported'].append({'name': nms[0], 'size': size, 'fold_survivor': va in survivor_at})
        for a in here:
            if a in matched:
                continue
            sz, st, sym = by_addr[a]
            nms = sorted(names_at.get(a, {sym}))
            f = next((folded_into[(n, m)] for n in nms if (n, m) in folded_into), None)
            if f is None:
                f = next((folded_into[('??_E' + n[4:], m)] for n in nms
                          if n.startswith('??_G') and ('??_E' + n[4:], m) in folded_into), None)
            where = [mm for n in nms for v, mm in placed_any.get(n, []) if mm != m]
            if f is not None:
                T['orig_here_folded_elsewhere'].append({'name': sym, 'orig_va': '%#x' % a, 'size': sz,
                                                        'survivor': f[1], 'survivor_member': f[0]})
            elif where:
                T['orig_here_selected_elsewhere'].append({'name': sym, 'orig_va': '%#x' % a, 'size': sz,
                                                          'linked_in': where[0]})
            elif any((n, m) in disc for n in nms):
                T['orig_here_discarded'].append({'name': sym, 'orig_va': '%#x' % a, 'size': sz, 'status': st})
            else:
                T['orig_here_absent'].append({'name': sym, 'orig_va': '%#x' % a, 'size': sz, 'status': st,
                                              'defined': any(n in funcs for n in nms)})
        # original functions no report covers: an exported function start behind the end of a MATCH function
        for lo, hi in rng[m].get('.text', []):
            for g in starts[bisect.bisect_left(starts, lo):bisect.bisect_left(starts, hi)]:
                if g in by_addr:
                    continue
                k = bisect.bisect_right(addrs, g) - 1
                prev = addrs[k] if k >= 0 and addrs[k] >= lo else None
                if prev is None or (by_addr[prev][1] == 'MATCH' and g >= prev + by_addr[prev][0]):
                    k2 = bisect.bisect_right(starts, g)
                    end = min(starts[k2] if k2 < len(starts) else hi, hi)
                    data = oimg.read(g, end - g)
                    n = len(data)
                    while n and data[n - 1] == 0xCC:
                        n -= 1
                    T['uncovered'].append(['%#x' % g, n])
        # order: the matched functions' original addresses must rise with their linked addresses
        seq = [a for va, a in sorted(order_pairs)]
        T['order_breaks'] = sum(1 for x, y in zip(seq, seq[1:]) if y < x)
        T['n_matched'] = len(matched)
        R['text'] = T
        tot['size_diff'] += sum(x['linked'] - x['orig'] for x in T['size_diff'])
        for c in ('kept_here_orig_elsewhere', 'kept_here_unreported'):
            tot[c] += sum(x['size'] for x in T[c])
        for c in ('orig_here_folded_elsewhere', 'orig_here_selected_elsewhere', 'orig_here_discarded', 'orig_here_absent'):
            tot[c] -= sum(x['size'] for x in T[c])
        tot['uncovered'] -= sum(n for a, n in T['uncovered'])
        res['members'][m] = R
    res['text_totals'] = tot
    print('== .text account (bytes, unpadded):')
    for c in cats:
        print('  %-30s %+7d' % (c, tot[c]))
    print('== members with a span delta (group: delta), [order breaks among placed functions]')
    for m in order:
        d = {g: v['delta'] for g, v in res['members'][m]['spans'].items() if v['delta']}
        ob = res['members'][m]['text']['order_breaks']
        if d or ob:
            print('  %-44s %s%s' % (m, ' '.join('%s%+d' % (g, v) for g, v in d.items()), ' [order %d]' % ob if ob else ''))

    # ---- fold groups
    res['groups'] = []
    cnt = {}
    for s_, sm_, rep_ in icf:
        allm = [(s_, sm_)] + list(rep_)
        homes = {}
        for nm, mm in allm:
            if mm in rng:
                h = home(nm, mm)
                if h is not None:
                    homes[(nm, mm)] = h
        if sm_ not in rng:
            verdict = 'library'
        elif (s_, sm_) in homes:
            verdict = 'ok'
        elif any(mm == sm_ for (nm, mm) in homes):
            verdict = 'twin'          # another copy of the same object is the original's (same size, other place)
        elif homes:
            verdict = 'race'          # the original keeps a copy in another object
        else:
            verdict = 'unknown'
        f = funcs_key(objpath.get(sm_), s_)
        cnt[verdict] = cnt.get(verdict, 0) + 1
        res['groups'].append({'survivor': s_, 'member': sm_, 'verdict': verdict, 'key': f,
                              'orig_keeps': sorted({'%#x %s' % (h, mm) for (nm, mm), h in homes.items()}),
                              'overfold': len(set(homes.values())) > 1,
                              'live_members': sorted({mm for nm, mm in allm}), 'replaced': rep_})
    print('== fold groups: %d  %s' % (len(icf), json.dumps(cnt)))
    for g in res['groups']:
        if g['verdict'] in ('race', 'twin') or g['overfold']:
            print('  %-5s%s key %s  %s kept in %s; original keeps %s' % (
                g['verdict'], ' OVERFOLD' if g['overfold'] else '', g['key'], g['survivor'][:70], g['member'],
                ', '.join(g['orig_keeps'])))
    # ---- data: what each object defines against its original ranges, and the names no object defines
    print('== data: object sections against the member\'s original range (bytes; plain + COMDAT sections of the object)')
    res['data'] = {}
    for m in order:
        if not objpath.get(m):
            continue
        o = CoffObject.load(objpath[m])
        row = {}
        for g in ('.data', '.bss'):
            have = sum((len(x.data) if x.data else x.size) for x in o.sections if x.name == g)
            want = sum(b_ - a_ for a_, b_ in rng[m].get(g, []))
            row[g] = {'orig': want, 'object': have}
        res['data'][m] = row
        if any(abs(v['orig'] - v['object']) >= 16 for v in row.values()):
            print('  %-44s %s' % (m, '  '.join('%s %d / %d (%+d)' % (g, v['orig'], v['object'], v['object'] - v['orig'])
                                                for g, v in row.items() if abs(v['orig'] - v['object']) >= 16)))
    try:
        un = json.load(open(os.path.join(out, 'unresolved.json')))
    except OSError:
        un = {}

    def data_owner(va):
        for m in order:
            for g, rs in rng[m].items():
                for lo, hi in rs:
                    if lo <= va < hi:
                        return m, g
        return None, None
    lacking = {}
    for nm, va in un.get('absolute', {}).items():
        m, g = data_owner(va)
        lacking.setdefault(m or '?', []).append([nm, '%#x' % va, g])
    res['filler'] = {'absolute_by_owner': lacking, 'alias': un.get('alias', {}), 'unknown': un.get('unknown', []),
                     'renamed': un.get('renamed', [])}
    print('== names no object defines: %d at a known address (by owning member below), %d aliases of a defined '
          'name, %d of unknown address, %d renamed duplicates' % (len(un.get('absolute', {})), len(un.get('alias', {})),
                                                                  len(un.get('unknown', [])), len(un.get('renamed', []))))
    for m, v in sorted(lacking.items(), key=lambda kv: -len(kv[1])):
        print('  %-44s %3d  %s' % (m, len(v), ' '.join(x[0] for x in v[:4])[:150]))
    res['loads'] = loads
    res['un'] = {'referenced_in': un.get('referenced_in', {})}
    checklist(out, order, res, by_tu, own_of)
    res['n_discarded'] = len(discarded)
    json.dump(res, open(os.path.join(out, 'report.json'), 'w'), indent=0)


if __name__ == '__main__':
    main(sys.argv[1:])
