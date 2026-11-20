r"""FileManager.dll relink: search the /OPT:ICF model input for edits that give the original's
survivors (docs/filemanager.md, link710-icf.md).

  fm_icfsearch.py [--set NAME=SIZE[:N]] ... [--drop NAME] ... [--pairs] [--adds] [--tail2]
                  [--nodrops] [--show]

Starts from fm_icf.model() (our relinked objects + the CRT keys), applies the --set edits
(evidence-based, e.g. a DIFF function's original raw size), then tries
  * every single drop of one of our code COMDATs ("our object emits a COMDAT the original
    did not"),
  * with --adds: one extra dead node per object with the key (nreloc, size) of every existing
    node, inserted at every position inside that object ("the original emitted one more"),
  * with --pairs: every pair of drops among the dead (/OPT:REF-discarded) nodes,
  * with --tail2: two extra dead nodes at the Placeholder.obj position (after the last object),
(--drop removes nodes from the base model, --nodrops skips the single-drop pass) and prints the edits that give 0 wrong groups.  Unlike fm_icf.py the check is per survivor
*symbol* where the object alone is ambiguous: the std exception dtor group must keep
`~out_of_range` (the copy compiled on demand after `_Tree::erase`, original 0x10001fa0,
followed by the out_of_range copy ctor 0x10001fc0), not the in-class `~logic_error`.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fm_icf  # noqa: E402
import linkicf  # noqa: E402

# survivor wanted, by a substring of any member's name: (object, symbol substring or None)
WANT = {'??1logic_error@std@@UAE@XZ': ('BigFile', '??1out_of_range@'),
        '??4CArchiveProto@@': ('FileManager', None),
        '??0_Node@': ('BigFile', None), '?_Inc@': ('BigFile', None), '?_Max@': ('BigFile', None),
        '?_Min@': ('BigFile', None), '?_Lrotate@': ('IniFile', None), '?_Rrotate@': ('IniFile', None),
        '?erase@?$_Tree@V?$_Tmap_traits@HPAUstrSection': ('BigFile', None)}


def groups(m):
    g = {}
    for k, v in m.items():
        if k != v and not k.startswith('<'):
            g.setdefault(v, []).append(k)
    return g


def bad_groups(owner, m):
    """Survivors of the fold map m whose object (or symbol, per WANT) differs from the original's."""
    bad = []
    for v, ks in groups(m).items():
        members = [v] + ks
        if all(owner.get(x) == 'UserPath' for x in members):
            continue
        for pat, (obj, sym) in WANT.items():
            if any(pat in x for x in members):
                if owner.get(v) != obj or (sym and sym not in v):
                    bad.append(v)
                break
    return bad


AUX = {}


def run(secs, owner):
    return bad_groups(owner, linkicf.fold([dict(s) for s in secs], aux=AUX))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--set', action='append', default=[])
    ap.add_argument('--drop', action='append', default=[])
    ap.add_argument('--pairs', action='store_true')
    ap.add_argument('--adds', action='store_true')
    ap.add_argument('--show', action='store_true', help='print the wrong groups of the base model')
    ap.add_argument('--tail2', action='store_true', help='two extra dead nodes at the Placeholder position')
    ap.add_argument('--nodrops', action='store_true')
    a = ap.parse_args(argv)
    secs, owner, m, aux = fm_icf.model(a.set, (), a.drop)
    AUX.update(aux)
    base = bad_groups(owner, m)
    print('base: %d wrong: %s' % (len(base), ', '.join(x[:40] for x in base)))
    ours = [i for i, s in enumerate(secs) if not s['name'].startswith('<lib') and s['bucket'] == '.text']
    hits = 0
    for i in ([] if a.nodrops else ours):
        t = secs[:i] + secs[i + 1:]
        b = run(t, owner)
        if len(b) <= 1:
            print('drop %-4s %-6s %s -> %d %s' % (len(b) == 0 and 'OK' or '', owner.get(secs[i]['name'], '?'),
                                               secs[i]['name'][:70], len(b), ' '.join(x[:30] for x in b)))
            hits += len(b) == 0
    if a.pairs:
        dead = [i for i in ours if secs[i].get('removed')]
        for x in range(len(dead)):
            for y in range(x + 1, len(dead)):
                i, j = dead[x], dead[y]
                t = [s for k, s in enumerate(secs) if k not in (i, j)]
                if not run(t, owner):
                    print('drop2 OK %s | %s' % (secs[i]['name'][:50], secs[j]['name'][:50]))
                    hits += 1
    if a.adds:
        keys = sorted({(len(s['relocs']), len(s['data'])) for s in secs})
        objs = {}
        for i in ours:
            objs.setdefault(owner.get(secs[i]['name']), []).append(i)
        for obj, idx in objs.items():
            for pos in range(idx[0], idx[-1] + 2):
                for n, size in keys:
                    node = {'name': '<add>', 'data': b'\xfe' * size, 'removed': True, 'bucket': '.text',
                            'relocs': [(4 * j, 6, '<add %d>' % j) for j in range(n)]}
                    t = secs[:pos] + [node] + secs[pos:]
                    if not run(t, owner):
                        print('add OK %s before #%d (%s): key (%d, %d)' % (
                            obj, pos, secs[pos]['name'][:50] if pos < len(secs) else '-', n, size))
                        hits += 1
    if a.tail2:
        # two extra dead nodes after the last object (the Placeholder.obj position): keys from the
        # existing ones and one size above each (a key between two existing ones)
        keys = sorted({(len(s['relocs']), len(s['data']) + d) for s in secs for d in (0, 1)})
        pos = max(ours) + 1
        for x in range(len(keys)):
            for y in range(x, len(keys)):
                nodes = []
                for k, (n, size) in enumerate((keys[x], keys[y])):
                    nodes.append({'name': '<add%d>' % k, 'data': bytes([0xf0 + k]) * size, 'removed': True, 'bucket': '.text',
                                  'relocs': [(4 * j, 6, '<add%d %d>' % (k, j)) for j in range(n)]})
                for order in ((0, 1), (1, 0)) if x != y else ((0, 1),):
                    t = secs[:pos] + [nodes[order[0]], nodes[order[1]]] + secs[pos:]
                    if not run(t, owner):
                        print('tail2 OK keys %s %s' % (keys[x if order[0] == 0 else y], keys[y if order[0] == 0 else x]))
                        hits += 1
    print('%d solutions' % hits)


if __name__ == '__main__':
    main(sys.argv[1:])
