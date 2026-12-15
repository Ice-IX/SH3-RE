r"""Bounded, reproducible search over sh3.exe's phantom imports (docs/sh3exe-link.md "The remaining
50 IAT slots").

The current phantom set is layouts/sh3exe_phantoms.json (60 entries: member, import symbol,
anchor survivor + side) plus atls' realloc (phantomfit.KNOWN_PHANTOMS).  Each entry becomes a
(gap, dll) pair of phantomfit's model: gap = the anchor's index in the survivor load sequence
(+1 when side = +1); dll = the import library the relink's /VERBOSE log loads the symbol from.

    python iat_phantom_search.py BUILD                 cost of the current set (must equal the relink)
    python iat_phantom_search.py BUILD search OUT.json bounded neighbourhood search, all results to OUT

The search is deterministic (no randomness) and bounded:
  1. remove each phantom (61 runs);
  2. relabel each phantom to every DLL allowed at its gap (phantomfit.allowed_labels);
  3. move each phantom to every gap inside its member's window (the survivor-sequence range
     between the first and the last import that member inserts, EFFECTIVE_MEMBER brackets in the
     layout, here approximated by the gaps of all phantoms of the same member +- WINDOW);
  4. add one phantom at every gap with every allowed label (the greedy step), on top of the set;
  5. the best two single changes of 1-4 combined (pairs among the top PAIR_TOP).
Every evaluated candidate's cost is written to OUT with its description, so a result can be
replayed with `cost`.

Environment: SH3_PHANTOM_FIT=1 evaluates the layout's FITTED variant (sh3exe_phantoms_fit.json applied).
Relinking analysis (sh3.exe IAT).
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import phantomfit as PF  # noqa: E402

PHANTOMS = os.path.join(os.path.dirname(HERE), 'layouts', 'sh3exe_phantoms.json')
WINDOW = 3
PAIR_TOP = 40


def symbol_dlls(build):
    """{__imp_ symbol: dll} from the relink's /VERBOSE log (Found ... (sym) ... Loaded lib(dll))."""
    out, cur = {}, None
    for line in open(os.path.join(build, 'link.log'), errors='replace'):
        m = re.search(r'Found .*\((__imp_\S+)\)\s*$', line) or re.search(r'Found (__imp_\S+)\s*$', line)
        if m:
            cur = m.group(1)
            continue
        m = re.search(r'Loaded \S+\((\S+\.(?:dll|act|DLL))\)', line)
        if m and cur:
            out.setdefault(cur, m.group(1))
            cur = None
    return out


def current(build):
    """[(gap, dll, description)] of the layout's phantoms."""
    seq = PF.sequence()
    pos = {x: i for i, x in enumerate(seq)}
    dlls = symbol_dlls(build)
    out = []
    spec = json.load(open(PHANTOMS))
    if os.environ.get('SH3_PHANTOM_FIT') == '1':     # the layout's FITTED variant (sh3exe_phantoms_fit.json)
        fit = json.load(open(os.path.join(os.path.dirname(PHANTOMS), 'sh3exe_phantoms_fit.json')))
        spec = [ph for ph in spec if ph['symbol'] not in fit['replace']] + fit['add']
    for ph in spec:
        a = pos[tuple(ph['anchor'])]
        g = a + 1 if ph['side'] > 0 else a
        d = dlls.get(ph['symbol'])
        if d is None:
            raise SystemExit('no DLL for %s in %s/link.log' % (ph['symbol'], build))
        # the image's DLL names (case as in the import directory)
        d = next((s for s in PF.SWEEP if s.lower() == d.lower()), d)
        out.append((g, d, '%s %s' % (ph['member'], ph['symbol'])))
    return out


def cost(ph, ref):
    """(mismatched IAT slots, {dll: count}) of a phantom list against the reference IAT."""
    mm = PF.mismatches(PF.predict([(g, d) for g, d, _ in ph]), ref)
    return sum(mm.values()), {d: v for d, v in mm.items() if v}


def search(build, out_path):
    """Steps 1-5 of the module doc; every candidate's cost goes to out_path (JSON)."""
    ref = PF.image_iat(PF.IMAGE)
    base = current(build)
    c0, by0 = cost(base, ref)
    results = [{'move': 'base', 'cost': c0, 'by_dll': by0}]
    print('base: %d %s' % (c0, by0), flush=True)
    singles = []

    def ev(desc, ph, change):
        c, by = cost(ph, ref)
        results.append({'move': desc, 'cost': c, 'by_dll': by})
        singles.append((c, desc, change))

    n = len(base)
    for i in range(n):
        ev('remove %d (%s)' % (i, base[i][2]), base[:i] + base[i + 1:], ('rm', i))
    for i, (g, d, w) in enumerate(base):
        for l in PF.allowed_labels(g):
            if l != d:
                ev('relabel %d %s -> %s' % (i, d, l), base[:i] + [(g, l, w)] + base[i + 1:], ('lab', i, l))
    members = {}
    for i, (g, d, w) in enumerate(base):
        members.setdefault(w.split()[0], []).append(g)
    for i, (g, d, w) in enumerate(base):
        gs = members[w.split()[0]]
        for g2 in range(max(0, min(gs) - WINDOW), min(len(PF.sequence()), max(gs) + WINDOW) + 1):
            if g2 != g and d in PF.allowed_labels(g2):
                ev('move %d gap %d -> %d' % (i, g, g2), base[:i] + [(g2, d, w)] + base[i + 1:], ('mv', i, g2))
    for g in range(len(PF.sequence()) + 1):
        for l in PF.allowed_labels(g):
            ev('add gap %d %s' % (g, l), base + [(g, l, 'added')], ('add', g, l))
    singles.sort(key=lambda x: x[0])
    print('best single changes:', [(c, d) for c, d, _ in singles[:8]], flush=True)

    def apply(ph, ch):
        # the phantom list with one recorded change ('rm' / 'lab' / 'mv' / 'add') applied
        ph = list(ph)
        if ch[0] == 'rm':
            ph[ch[1]] = None
        elif ch[0] == 'lab':
            g, d, w = ph[ch[1]]
            ph[ch[1]] = (g, ch[2], w)
        elif ch[0] == 'mv':
            g, d, w = ph[ch[1]]
            ph[ch[1]] = (ch[2], d, w)
        else:
            ph.append((ch[1], ch[2], 'added'))
        return ph
    top = singles[:PAIR_TOP]
    for a in range(len(top)):
        for b in range(a + 1, len(top)):
            ca, cb = top[a][2], top[b][2]
            if ca[0] != 'add' and cb[0] != 'add' and ca[1] == cb[1]:
                continue
            ph = [x for x in apply(apply(base, ca), cb) if x is not None]
            c, by = cost(ph, ref)
            results.append({'move': 'pair: %s + %s' % (top[a][1], top[b][1]), 'cost': c, 'by_dll': by})
    results.sort(key=lambda r: r['cost'])
    json.dump(results, open(out_path, 'w'), indent=0)
    print('evaluated %d; best %s' % (len(results), [(r['cost'], r['move']) for r in results[:6]]))
    return results


def main(argv):
    build = argv[0]
    if len(argv) > 2 and argv[1] == 'search':
        search(build, argv[2])
        return 0
    c, by = cost(current(build), PF.image_iat(PF.IMAGE))
    print('current phantom set: %d mismatched IAT slots %s' % (c, by))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
