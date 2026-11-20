"""SUPERSEDED by re/tools/clorder.py (predict/solve/obj; see re/docs/cl-data-order.md), which also
models dynamic-init objects ($S numbering).  Kept for reference.

Choose global-variable names whose cl 13.10 layout order matches the original binary.

cl 13.10 does not lay out a TU's globals in declaration order; the order is a function of
the names (symbol-table hash order).  Given, in the required address order, a list of
groups (one per variable: a declaration template and candidate names), this compiles all
candidates together, reads their relative order and picks one name per group so that the
chosen names come out in the required order (then verifies with a final compile).

Usage: mission_bssorder.py spec.json
spec.json: {"prelude": "struct X;", "section": ".bss",
            "groups": [["int %s;", ["g_a", "g_b"]], ["X* %s;", ["g_p", "s_p"]], ...]}
"""
import json
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(__file__))
from cc import SYSTEM_INCLUDES, VC  # noqa: E402
import cltmp  # noqa: E402
from coff import CoffObject  # noqa: E402


def layout(src_text, section):
    """Compile src_text with cl /O2 in a temp dir; {symbol: offset} of the symbols in `section`."""
    d = tempfile.mkdtemp()
    cpp = os.path.join(d, 't.cpp')
    obj = os.path.join(d, 't.obj')
    open(cpp, 'w').write(src_text)
    env = dict(os.environ, INCLUDE=os.pathsep.join(SYSTEM_INCLUDES),
               PATH=os.path.join(VC, 'bin') + os.pathsep + os.environ.get('PATH', ''))
    r = cltmp.run([os.path.join(VC, 'bin', 'cl.exe'), '/nologo', '/c', '/O2', '/Fo' + obj, cpp],
                  env=env, capture_output=True, text=True, cwd=d)
    if r.returncode:
        raise SystemExit(r.stdout + r.stderr)
    o = CoffObject.load(obj)
    out = {}
    for s in o.symbols:
        if s.secnum > 0 and o.section(s.secnum).name == section and s.name != section:
            out[s.name] = s.value
    return out


def demangled_key(name):
    # ?name@@3... -> name
    return name[1:].split('@@')[0] if name.startswith('?') else name.lstrip('_')


def main(argv):
    spec = json.load(open(argv[0]))
    section = spec.get('section', '.bss')
    pre = spec.get('prelude', '')
    lines = [pre]
    for tmpl, names in spec['groups']:
        for n in names:
            lines.append(tmpl % n)
    lay = layout('\n'.join(lines) + '\n', section)
    pos = {demangled_key(k): v for k, v in lay.items()}
    order = sorted(pos, key=lambda k: pos[k])
    rank = {n: i for i, n in enumerate(order)}
    # DP over groups: best chain with increasing rank
    groups = [names for _, names in spec['groups']]
    prev = {n: None for n in groups[0] if n in rank}
    chains = [{n: [n] for n in groups[0] if n in rank}]
    for g in groups[1:]:
        cur = {}
        for n in g:
            if n not in rank:
                continue
            best = None
            for p, ch in chains[-1].items():
                if rank[p] < rank[n] and (best is None or rank[p] > rank[best[-1]]):
                    best = ch
            if best:
                cur[n] = best + [n]
        if not cur:
            print('no increasing choice for group', g)
            print('order:', ' '.join(order))
            return 1
        chains.append(cur)
    # pick chain whose last element has smallest rank (most slack); any works
    final = min(chains[-1].values(), key=lambda ch: rank[ch[-1]])
    src = [pre] + [tmpl % n for (tmpl, _), n in zip(spec['groups'], final)]
    lay2 = layout('\n'.join(src) + '\n', section)
    got = [demangled_key(k) for k in sorted(lay2, key=lambda k: lay2[k])]
    print('chosen  :', ' '.join(final))
    print('verified:', ' '.join(got), 'OK' if got == final else 'MISMATCH')
    for k in sorted(lay2, key=lambda k: lay2[k]):
        print('  +%04x %s' % (lay2[k], k))
    return 0 if got == final else 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
