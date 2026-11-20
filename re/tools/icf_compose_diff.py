"""icf_compose_diff.py BASE SETRUN M1,M2.. [PREFIX] (env ICF_COMPOSE_ROOT): where the composed ICF model of a set
(icf_compose.model_set) differs from that set's real link.  Per object: code COMDAT nodes the real link has and
the model lacks (and the reverse), removed-flag (/VERBOSE discard) differences, and the folds of the two arrays
(survivor changes).  BASE and SETRUN are run_members.py directories under ICF_COMPOSE_ROOT; the singles are
<PREFIX>_<member> (default s1)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import icf_compose as C
import linkicf, icf_promote as I


def real_nodes(run):
    """the real link's array as model_set builds it (each COMDAT name once, at its first object)"""
    secs, owner, aux = C.model_set(run, [], {})
    out = {}
    for s in secs:
        out.setdefault(owner[s['name']], []).append((s['name'], bool(s.get('removed'))))
    return out


def main():
    base = os.path.join(C.ROOT, sys.argv[1])
    run = os.path.join(C.ROOT, sys.argv[2])
    S = sys.argv[3].split(',')
    pref = sys.argv[4] if len(sys.argv) > 4 else 's1'
    singles = {m: C.single(m, pref) for m in S}
    secs, owner, aux = C.model_set(base, S, singles)
    model = {}
    for s in secs:
        model.setdefault(owner[s['name']], []).append((s['name'], bool(s.get('removed'))))
    real = real_nodes(run)
    for t in sorted(set(model) | set(real)):
        m, r = dict(model.get(t, [])), dict(real.get(t, []))
        only_r = [n for n in r if n not in m]
        only_m = [n for n in m if n not in r]
        flag = [n for n in r if n in m and r[n] != m[n]]
        if only_r or only_m or flag:
            print(t)
            for n in only_r:
                print('   real only  ', n, '(removed)' if r[n] else '')
            for n in only_m:
                print('   model only ', n, '(removed)' if m[n] else '')
            for n in flag:
                print('   removed flag real %s model %s  %s' % (r[n], m[n], n))
    # the folds: real link's groups (icf_promote.check reproduces link.log) against the model's
    fm = linkicf.fold(secs, aux=aux)
    rs, ro, ra = C.model_set(run, [], {})
    rfm = linkicf.fold(rs, aux=ra)
    g1, g2 = I.groups(fm), I.groups(rfm)
    print('model groups %d, real-array groups %d' % (len(g1), len(g2)))
    for r_, mem in sorted(g2.items()):
        if g1.get(r_) != mem:
            print('  real ', r_[:70], sorted(x[:50] for x in mem - {r_}))
    for r_, mem in sorted(g1.items()):
        if g2.get(r_) != mem:
            print('  model', r_[:70], sorted(x[:50] for x in mem - {r_}))


if __name__ == '__main__':
    main()
