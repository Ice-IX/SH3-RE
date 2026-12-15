"""ICF survivor searches constrained by the .reloc dead-DIR32 delta (docs/link710-icf.md).

  python re/tools/icf3_search.py <layout> --dir32 -5 [--maxn 5] [--obj EvLaunch] [--build DIR]
        [--drop NAME|#N ...] [--move NAME>POS ...] [--add P:S:R ...] [--only REGEX] [--extra-moves]

--dir32 D (D < 0): every set of at most --maxn dead (/OPT:REF-discarded) COMDATs of ours whose DIR32
relocations add up to -D is dropped from the model input, and the sets that give every wanted survivor
(icf2_search score: the groups decided by icf_want_from_image) are printed.  The .reloc VirtualSize of
the original minus ours (icf3_try.py) is 2 bytes per dead DIR32, so D is a hard constraint.
--extra-moves: (planned: for every hit-less drop set, also try one dead node moved inside its object;
not implemented -- argparse rejects the flag.)
--single [--keys SIZE:NREL,..]: one-edit search instead (drops, moves, adds); --want, --best: see --help.
Relinking experiment (ICF survivors of the plugin relinks).
"""
import argparse
import contextlib
import io
import itertools
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import icf2_search as S  # noqa: E402
import linkicf  # noqa: E402


def dir32(s):
    """Number of DIR32 relocations of a model section."""
    return sum(1 for x in s['relocs'] if x[1] == 6)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('name')
    ap.add_argument('--build')
    ap.add_argument('--dir32', type=int, default=None)
    ap.add_argument('--want', action='append', default=[],
                    help='REGEX=#N: the group with a member matching REGEX must keep .text node #N instead of '
                         'the audit want (a survivor the audit window misjudges, e.g. an ORDER line)')
    ap.add_argument('--single', action='store_true',
                    help='single edits: drop one dead node, move one dead node inside its object, add one '
                         'dead node of a key of --keys (default: every 0-relocation key) at every position')
    ap.add_argument('--keys', help='--single: SIZE:NREL,... keys to add')
    ap.add_argument('--maxn', type=int, default=5)
    ap.add_argument('--obj', help='only dead nodes of this object')
    ap.add_argument('--drop', action='append', default=[])
    ap.add_argument('--move', action='append', default=[])
    ap.add_argument('--add', action='append', default=[])
    ap.add_argument('--only', help='groups (member regex) that must become right; right ones must stay right')
    ap.add_argument('--best', type=int, default=0, help='also print sets reaching at least this score')
    a = ap.parse_args(argv)
    import freshbuild
    build = freshbuild.build_dir(a.name, a.build)   # never the shared, possibly stale build\relink\<name>
    with contextlib.redirect_stdout(io.StringIO()):
        r, secs, owner, aux, groups = S.setup(a.name, build)
    text = [s for s in secs if s.get('bucket', '.text') == '.text' and not s['name'].startswith('<')]
    nm = lambda n: text[int(n[1:])]['name'] if n.startswith('#') else n
    drop0 = [nm(n) for n in a.drop]
    moves = [(nm(x.rsplit('>', 1)[0]), int(x.rsplit('>', 1)[1])) for x in a.move]
    adds = [tuple(int(y) for y in x.split(':')) for x in a.add]
    run = lambda d: linkicf.fold(S.apply(secs, drop0 + list(d), adds, moves), aux=aux)
    for w in a.want:
        rx, n = w.rsplit('=', 1)
        node = nm(n)
        for g in groups:
            if any(re.search(rx, x) for x in g['members']):
                g['keep'] = [node]
                break
        else:
            gs = [g0 for g0 in r['groups'] if any(re.search(rx, x) for x in g0['members'])]
            if not gs:
                raise SystemExit('--want: no group matches %s' % rx)
            groups.append(dict(gs[0], keep=[node]))
    m0 = run(())
    if a.only:
        okg = [g for g in groups if S.score(m0, [g])]
        tg = [g for g in groups if not S.score(m0, [g]) and any(re.search(a.only, x) for x in g['members'])]
        groups = okg + tg
    full = len(groups)
    print('base score %d/%d' % (S.score(m0, groups), full))
    if a.single:
        single(a, text, owner, secs, aux, groups, drop0, adds, moves)
        return
    dead = [s for s in text if s.get('removed') and s['name'] not in drop0 and dir32(s) > 0
            and (not a.obj or owner.get(s['name']) == a.obj)]
    need = -a.dir32
    hits, n = 0, 0
    for k in range(1, a.maxn + 1):
        for combo in itertools.combinations(dead, k):
            if sum(dir32(s) for s in combo) != need:
                continue
            n += 1
            sc = S.score(run([s['name'] for s in combo]), groups)
            if sc == full or (a.best and sc >= a.best):
                hits += sc == full
                print('%s %d/%d drop %s' % ('HIT ' if sc == full else 'best', sc, full,
                                            ' + '.join('#%d' % text.index(s) for s in combo)))
    print('%d sets tried, %d hits' % (n, hits))


def single(a, text, owner, secs, aux, groups, drop0, adds, moves):
    """--single: every one-edit change (drop a dead node, move it inside its object, add a dead
    node of a --keys key) that makes every group right; returns the hit descriptions."""
    full = len(groups)
    run = lambda d=(), ad=(), mv=(): S.score(linkicf.fold(S.apply(secs, drop0 + list(d), adds + list(ad),
                                                                     moves + list(mv)), aux=aux), groups)
    hits = []
    for s in text:
        if s.get('removed') and s['name'] not in drop0 and run(d=[s['name']]) == full:
            hits.append('drop #%d %s' % (text.index(s), s['name'][:60]))
    span = {}
    for i, s in enumerate(text):
        span.setdefault(owner.get(s['name']), []).append(i)
    for i, s in enumerate(text):
        if not s.get('removed'):
            continue
        ix = span[owner.get(s['name'])]
        for p in range(ix[0], ix[-1] + 1):
            if p != i and run(mv=[(s['name'], p)]) == full:
                hits.append('move #%d>%d %s' % (i, p, s['name'][:60]))
    if a.keys:
        keys = [tuple(int(y) for y in x.split(':')) for x in a.keys.split(',')]
    else:
        keys = sorted({(len(s['data']), 0) for s in text if not s['relocs']})
    for pos in range(len(text) + 1):
        for size, nrel in keys:
            if run(ad=[(pos, size, nrel)]) == full:
                hits.append('add %d:%d:%d' % (pos, size, nrel))
    print('\n'.join(hits) or 'no edit found')


if __name__ == '__main__':
    main(sys.argv[1:])
