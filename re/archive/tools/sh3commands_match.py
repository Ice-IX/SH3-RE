r"""Name-bound variant of sh3match.py for iterating on one TU (sh3commands agent).

Usage: sh3commands_match.py <TU.cpp> [--show] [--only ADDR[,ADDR...]] [--keep]

sh3match.py binds each annotation to the most similar compiled function, which
mis-binds while functions still differ.  Here each annotation is bound to the
function *defined right after it* in the source: the qualified name is parsed
from the next definition line (Class::Method, ~Class, free function) and looked
up among the compiled symbols.  Use sh3match.py for the official result.
"""
import argparse
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
import sh3match as S  # noqa: E402
from coff import CoffObject  # noqa: E402
from image import Image  # noqa: E402
from match import match_object, show_diff  # noqa: E402
from symbols import SymbolDB, imports_of  # noqa: E402

DEF = re.compile(r'^(?:.*?[\s\*&])??((?:\w+::)*~?\w+)\s*\(')


def parse_targets(cpp):
    """[(kind, address, annotation line, qualified name of the following definition or None)]."""
    lines = open(cpp, encoding='latin1').read().split('\n')
    out = []
    for i, line in enumerate(lines):
        m = S.ANNOT.match(line)
        if not m:
            continue
        name = None
        for j in range(i + 1, min(i + 40, len(lines))):
            l = lines[j]
            sd = re.search(r"((?:\w+::)*\w+)::`scalar deleting destructor'", l)
            if sd:
                name = '??_G' + '@'.join(reversed(sd.group(1).split('::'))) + '@@'
                break
            if l.startswith('//') or not l.strip() or l.startswith('#'):
                continue
            mm = DEF.match(l)
            if mm and not l.rstrip().endswith(';'):
                name = mm.group(1)
                break
        out.append((m.group(1), int(m.group(2), 16), i + 1, name))
    return out


def decorated_prefix(qname):
    """Prefix of the MSVC decorated name of `A::B::f` ('?f@B@A@@', ctor ??0, dtor ??1);
    None for operators."""
    if qname.startswith('??'):
        return qname
    parts = qname.split('::')
    last = parts[-1]
    scope = list(reversed(parts[:-1]))
    if last.startswith('~'):
        return '??1' + '@'.join(scope) + '@@'
    if scope and last == scope[0]:
        return '??0' + '@'.join(scope) + '@@'
    if last.startswith('operator'):
        return None
    return '?' + '@'.join([last] + scope) + '@@'


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('cpp')
    ap.add_argument('--show', action='store_true')
    ap.add_argument('--only', default='')
    a = ap.parse_args(argv)
    # private scratch directory (object + cl's TMP) below sh3match.TMP_ROOT, removed afterwards
    work = S.make_workdir('sh3cmd')
    try:
        return _main(a, work)
    finally:
        shutil.rmtree(work, ignore_errors=True)


def _main(a, work):
    only = {int(x, 16) for x in a.only.split(',') if x}
    proj_dir, cfg = S.find_build_json(a.cpp)
    img = Image(S.IMAGES[cfg.get('image', 'sh3exe')])
    out_obj = os.path.join(work, '%s.obj' % os.path.splitext(os.path.basename(a.cpp))[0])
    S.compile_tu(a.cpp, proj_dir, cfg, out_obj, workdir=work)
    obj = CoffObject.load(out_obj)
    funcs = [n for n, sec in S.compiled_functions(obj)]
    db = SymbolDB(os.devnull)
    db.attach_imports(imports_of(S.IMAGES[cfg.get('image', 'sh3exe')]))
    targets = parse_targets(a.cpp)
    bound = []
    used = set()
    for kind, addr, line, qn in targets:
        sym = None
        pre = decorated_prefix(qn) if qn else None
        if pre:
            cands = [f for f in funcs if f.startswith(pre) and f not in used]
            if cands:
                sym = cands[0]
        if sym is None:
            print('NOSYM %08x line %-5d %s' % (addr, line, qn))
            continue
        used.add(sym)
        db.bind(sym, addr, source='annotation')
        bound.append((kind, addr, line, sym))
    res = {r.name: r for r in match_object(out_obj, img, db)}
    ok = 0
    for kind, addr, line, sym in bound:
        r = res.get(sym)
        good = r is not None and r.ok
        ok += good
        if only and addr not in only:
            continue
        print('%-5s %-4s %08x line %-5d %s %s' % ('MATCH' if good else 'DIFF', kind[:4], addr, line, sym,
                                                  '' if good else r.summary()[len('DIFF  00000000 '):] if r else '?'))
        if a.show and r and not good:
            show_diff(out_obj, img, r)
            for o, s_, e, f in r.reloc_errors:
                print('      reloc @+%#x %s expected %s found %s' % (o, s_, e if isinstance(e, str) else '%#x' % e,
                                                                  'n/a' if f is None else '%#x' % f))
    print('%d/%d match (name-bound)' % (ok, len(targets)))
    print('compiled functions not annotated:', [f for f in funcs if f not in used])


if __name__ == '__main__':
    main(sys.argv[1:])
