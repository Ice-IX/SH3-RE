"""ICF survivor search for any relinked layout (docs/link710-icf.md).

Wanted survivors come from icf_want_from_image.audit (the original image); the model input is
icf_want_from_image.generic_model of a relink directory (our objects' code COMDATs in
contribution order, /OPT:REF discards, the library keys of the real link).  Prints the model's
survivor of every decided group and searches single edits of the model input that give every
wanted survivor:
  drop NAME              a dead (discarded) COMDAT of ours not emitted
  add POS:SIZE:NREL      one more dead COMDAT with that key before .text index POS
  move NAME>POS          a COMDAT emitted elsewhere in its own object (emission order)
Edits can be given on the command line to test combinations.

Usage: icf2_search.py <layout> [--build DIR] [--drop N] [--add P:S:R] [--move N>P]
                      [--search] [--moves] [--only GROUPREGEX]
       further options (--list, --pairs, --maxrel, --add2, --imoves, --imoves-obj, --orig, --set): see --help.
Relinking experiment (ICF survivors of the DLL / .act relinks); without --build, a private relink (freshbuild.build_dir).
"""
import argparse
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import icf_want_from_image as W  # noqa: E402
import icfcheck  # noqa: E402
import linkicf  # noqa: E402


def setup(name, build, orig=False):
    """(audit result, model sections, owner, aux, decided groups) of a layout's relink."""
    r = W.audit(name, build)
    secs, owner, aux = W.generic_model(build)
    groups = [g for g in r['groups'] if g['keep']]
    if orig:
        secs = orig_order(secs, owner, r)
    return r, secs, owner, aux, groups


def orig_order(secs, owner, r):
    """Our .text COMDATs, each object's in the ORIGINAL's order: a node found once in the original
    (or a group's kept copy) is placed at its original address; every other node (dead, folded away
    there, DIFF code) stays glued after the node that precedes it in our object."""
    img = W.Image(r['image'])
    at = {}
    for g in r['groups']:
        for k, v in g.get('at', {}).items():
            at[k] = int(v, 16)
    folded = {x for g in r['groups'] for x in g['members'] if x not in g.get('keep', [])}
    text = [s for s in secs if s.get('bucket', '.text') == '.text' and not s['name'].startswith('<')]
    rest = [s for s in secs if s not in text]
    out, moved = [], 0
    objs = []
    for s in text:
        o = owner.get(s['name'])
        if not objs or objs[-1][0] != o:
            objs.append((o, []))
        objs[-1][1].append(s)
    for o, nodes in objs:
        chunks = []
        for s in nodes:
            n = s['name']
            va = None
            if not s.get('removed') and n not in folded:
                va = at.get(n)
                if va is None:
                    h = img.locate(s)
                    va = h[0] if len(h) == 1 else None
            if va is not None or not chunks:
                chunks.append([va, [s]])
            else:
                chunks[-1][1].append(s)
        last = -1
        for c in chunks:                # unlocated head chunk: before everything
            if c[0] is None:
                c[0] = last
            last = c[0]
        new = [x for c in sorted(chunks, key=lambda c: c[0]) for x in c[1]]
        moved += sum(1 for a, b in zip(new, nodes) if a is not b)
        out += new
    sys.stderr.write('orig order: %d of %d nodes moved\n' % (moved, len(text)))
    return out + rest


def score(m, groups):
    """Number of groups whose members all fold into one of the group's wanted (kept) copies."""
    ok = 0
    for g in groups:
        sv = {m.get(x, x) for x in g['members']}
        if len(sv) == 1 and sv <= set(g['keep']):
            ok += 1
    return ok


def apply(secs, drop=(), add=(), move=()):
    """A copy of the model input with the edits applied (drop names, move (name, pos), add
    (pos, size, nrel) dead nodes) to the .text bucket."""
    text = [s for s in secs if s.get('bucket', '.text') == '.text' and not s['name'].startswith('<')]
    rest = [s for s in secs if s not in text]
    t = [s for s in text if s['name'] not in drop]
    for name, pos in move:
        s = next(x for x in t if x['name'] == name)
        t.remove(s)
        t.insert(pos, s)
    for pos, size, nrel in sorted(add, reverse=True):
        t.insert(pos, {'name': '<dead %d:%d:%d>' % (pos, size, nrel), 'data': bytes([0x90 + pos % 7]) * size,
                       'bucket': '.text', 'removed': True,
                       'relocs': [(4 * j, 6, '<d%d_%d>' % (pos, j)) for j in range(nrel)]})
    return [dict(x) for x in t + rest]


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('name')
    ap.add_argument('--build')
    ap.add_argument('--drop', action='append', default=[])
    ap.add_argument('--add', action='append', default=[])
    ap.add_argument('--move', action='append', default=[])
    ap.add_argument('--search', action='store_true')
    ap.add_argument('--moves', action='store_true', help='also search single moves inside an object')
    ap.add_argument('--list', action='store_true', help='print the .text model input')
    ap.add_argument('--pairs', action='store_true', help='search drop+drop and drop+add pairs (6 processes)')
    ap.add_argument('--maxrel', type=int, default=99, help='--search/--pairs: only add keys with <= this many relocations')
    ap.add_argument('--only', help='search: groups (member regex) that must become right; the groups right '
                                   'now must stay right, the other wrong ones are ignored')
    ap.add_argument('--add2', help='SIZE:NREL,...@LO-HI: search pairs of dead adds with these keys at .text '
                                   'positions LO..HI (6 processes)')
    ap.add_argument('--imoves', help='REGEX: pair search over moves of dead nodes and nodes matching REGEX')
    ap.add_argument('--imoves-obj', help='--imoves: only nodes of this object')
    ap.add_argument('--orig', action='store_true', help="model each object's COMDATs in the original's order")
    ap.add_argument('--set', action='append', default=[],
                    help="NAME=SIZE: give a COMDAT of ours another size (the original's, for DIFF functions)")
    a = ap.parse_args(argv)
    import freshbuild
    build = freshbuild.build_dir(a.name, a.build)   # never the shared, possibly stale build\relink\<name>
    r, secs, owner, aux, groups = setup(a.name, build, a.orig)
    _setsizes(secs, a.set)
    adds = [tuple(int(x) for x in s.split(':')) for s in a.add]
    moves = [(s.rsplit('>', 1)[0], int(s.rsplit('>', 1)[1])) for s in a.move]
    _t0 = [s for s in secs if s.get('bucket', '.text') == '.text' and not s['name'].startswith('<')]
    moves = [(_t0[int(n[1:])]['name'] if n.startswith('#') else n, p) for n, p in moves]   # #N: --list index
    a.drop = [_t0[int(n[1:])]['name'] if n.startswith('#') else n for n in a.drop]
    run = lambda d=(), ad=(), mv=(): linkicf.fold(apply(secs, list(a.drop) + list(d), adds + list(ad),
                                                        moves + list(mv)), aux=aux)
    m = run()
    text = [s for s in secs if s.get('bucket', '.text') == '.text' and not s['name'].startswith('<')]
    if a.list:
        for i, s in enumerate(text):
            print('%3d %-12s %-70s %5d %3d%s' % (i, owner.get(s['name'], '?')[:12], s['name'][:70], len(s['data']),
                                                 len(s['relocs']), ' removed' if s.get('removed') else ''))
    idx = {s['name']: i for i, s in enumerate(text)}
    for g in groups:
        sv = sorted({m.get(x, x) for x in g['members']})
        good = len(sv) == 1 and sv[0] in g['keep']
        print('%-4s model %-60s want %s' % ('ok' if good else 'BAD', ','.join('%d:%s' % (idx.get(x, -1), x[:50]) for x in sv),
                                          ','.join('%d' % idx.get(x, -1) for x in g['keep'])))
    base = score(m, groups)
    if a.only:
        okg = [g for g in groups if score(m, [g])]
        tg = [g for g in groups if not score(m, [g]) and any(re.search(a.only, x) for x in g['members'])]
        print('only: %d right groups kept, %d target groups' % (len(okg), len(tg)))
        groups[:] = okg + tg
    print('score %d/%d (audit: %d bad, %d undecided)' % (base, len(groups), len(r['bad']), len(r['undecided'])))
    if not (a.search or a.moves or a.pairs or a.add2 or a.imoves):
        return
    hits = []
    full = len(groups)
    if a.search:
        for s in text:
            if s.get('removed') and score(run(d=[s['name']]), groups) == full:
                hits.append('drop %s' % s['name'])
        keys = sorted({(len(s['data']), len(s['relocs'])) for s in text if len(s['relocs']) <= a.maxrel})
        for pos in range(len(text) + 1):
            for size, nrel in keys:
                if score(run(ad=[(pos, size, nrel)]), groups) == full:
                    hits.append('add %d:%d:%d' % (pos, size, nrel))
    if a.moves:
        span = {}
        for i, s in enumerate(text):
            span.setdefault(owner.get(s['name']), []).append(i)
        for i, s in enumerate(text):
            if s['name'] in a.drop:
                continue
            ix = span[owner.get(s['name'])]
            for p in range(ix[0], ix[-1] + 1):
                if p != i and score(run(mv=[(s['name'], p)]), groups) == full:
                    hits.append('move %s>%d' % (s['name'], p))
    if a.pairs:
        import multiprocessing
        dead = [s['name'] for s in text if s.get('removed')]
        keys = sorted({(len(s['data']), len(s['relocs'])) for s in text if len(s['relocs']) <= a.maxrel})
        jobs = [((d1, d2), ()) for i, d1 in enumerate(dead) for d2 in dead[i + 1:]]
        jobs += [((d,), ((p, k[0], k[1]),)) for d in dead for p in range(len(text) + 1) for k in keys]
        with multiprocessing.Pool(6, _init, (a.name, build, a.drop, adds, moves, [g['members'] for g in groups], a.set, a.orig)) as pool:
            for job, ok in zip(jobs, pool.imap(_job, jobs, chunksize=64)):
                if ok:
                    hits.append('pair drop %s%s' % (' + '.join(job[0]), ' add %d:%d:%d' % job[1][0] if job[1] else ''))
    if a.imoves:
        # pairs of moves of nodes the original does not show (dead in ours, or matching the regex:
        # the copies ICF folded away there), each inside its own object
        import multiprocessing
        span = {}
        for i, s in enumerate(text):
            span.setdefault(owner.get(s['name']), []).append(i)
        inv = [s['name'] for s in text if s.get('removed') or re.search(a.imoves, s['name'])]
        if a.imoves_obj:
            inv = [n for n in inv if owner.get(n) == a.imoves_obj]
        single = [(n, p) for n in inv for p in range(span[owner[n]][0], span[owner[n]][-1] + 1)]
        jobs = [((), (), (x, y)) for i, x in enumerate(single) for y in single[i + 1:] if x[0] != y[0]]
        jobs += [((), (), (x,)) for x in single]
        print('imoves: %d nodes, %d jobs' % (len(inv), len(jobs)), flush=True)
        with multiprocessing.Pool(6, _init, (a.name, build, a.drop, adds, moves, [g['members'] for g in groups], a.set, a.orig)) as pool:
            for job, ok in zip(jobs, pool.imap(_job, jobs, chunksize=256)):
                if ok:
                    hits.append('imove ' + ' + '.join('%s>%d' % x for x in job[2]))
    if a.add2:
        import multiprocessing
        kk, rng = a.add2.split('@')
        keys = [tuple(int(y) for y in x.split(':')) for x in kk.split(',')]
        lo, hi = (int(x) for x in rng.split('-'))
        single = [(p, k[0], k[1]) for p in range(lo, hi + 1) for k in keys]
        jobs = [((), (x, y)) for i, x in enumerate(single) for y in single[i:]]
        with multiprocessing.Pool(6, _init, (a.name, build, a.drop, adds, moves, [g['members'] for g in groups], a.set, a.orig)) as pool:
            for job, ok in zip(jobs, pool.imap(_job, jobs, chunksize=256)):
                if ok:
                    hits.append('add2 %d:%d:%d + %d:%d:%d' % (job[1][0] + job[1][1]))
    print('\n'.join(hits) or 'no edit found')


_G = {}


def _setsizes(secs, sets):
    for kv in sets:
        n, size = kv.rsplit('=', 1)
        hit = [x for x in secs if x['name'] == n]
        if not hit:
            raise SystemExit('--set: no COMDAT %s' % n)
        for x in hit:
            x['data'] = (bytes(x['data']) + bytes(int(size)))[:int(size)]


def _init(name, build, drop, adds, moves, keep, sets=(), orig=False):
    import io
    import contextlib
    with contextlib.redirect_stdout(io.StringIO()):
        r, secs, owner, aux, groups = setup(name, build, orig)
    groups = [g for g in groups if g['members'] in keep]
    _setsizes(secs, sets)
    _G.update(secs=secs, aux=aux, groups=groups, drop=drop, adds=adds, moves=moves)


def _job(job):
    d, ad = job[:2]
    mv = job[2] if len(job) > 2 else ()
    g = _G
    m = linkicf.fold(apply(g['secs'], list(g['drop']) + list(d), g['adds'] + list(ad), g['moves'] + list(mv)),
                     aux=g['aux'])
    return score(m, g['groups']) == len(g['groups'])


if __name__ == '__main__':
    main(sys.argv[1:])
