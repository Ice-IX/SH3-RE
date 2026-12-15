"""Try SimData.h variants against StdAfx.cpp's compiler-generated members without touching the tree.

  simdata_hdrtry.py <variants.py> [name-substring ...]

variants.py defines VARIANTS = [(label, [(old, new), ...]), ...]; each (old, new) is applied to a
private copy of SimData.h (old must occur exactly once); (file, old, new) edits 'TVector.h' (a
private copy placed next to StdAfx.h) or 'StdAfx.cpp' instead.  The SimData directory is copied to a
temporary sibling directory (so the relative includes resolve), StdAfx.cpp is compiled there and
the annotated functions whose names contain one of the substrings are compared by name
(simdata_stdafx.diffs).  The copy is removed afterwards; no progress reports are written.
"""
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
import simdata_stdafx  # noqa: E402

SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
TVEC = r'E:\SH3\src\silenthunter_root\lib\include\TVector.h'


def main(argv):
    ns = {}
    exec(open(argv[0]).read(), ns)
    names = argv[1:] or None
    tmp = os.path.join(SRC, '_simdata_hdrtry_%d' % os.getpid())
    shutil.copytree(os.path.join(SRC, 'SimData'), tmp)
    try:
        # a private TVector.h next to StdAfx.h wins over the /I copy ("" includes search the
        # includer's directory first)
        shutil.copy(TVEC, os.path.join(tmp, 'TVector.h'))
        files = ('SimData.h', 'TVector.h', 'StdAfx.cpp')
        base = dict((f, open(os.path.join(tmp, f)).read()) for f in files)
        for label, reps in [('base', [])] + ns['VARIANTS']:
            cur = dict(base)
            ok = True
            for rep in reps:
                f, old, new = rep if len(rep) == 3 else ('SimData.h',) + tuple(rep)
                if cur[f].count(old) != 1:
                    print('%-20s pattern occurs %d times in %s: %r' % (label, cur[f].count(old), f, old[:60]))
                    ok = False
                    break
                cur[f] = cur[f].replace(old, new)
            if not ok:
                continue
            for f in files:
                open(os.path.join(tmp, f), 'w').write(cur[f])
            try:
                d = simdata_stdafx.diffs(os.path.join(tmp, 'StdAfx.cpp'), names)
            except BaseException as e:  # compile error (SystemExit)
                print('%-20s ERROR %s' % (label, str(e)[:300]))
                continue
            tot = sum(v for v in d.values() if v is not None)
            print('%-20s total %4d  %s' % (label, tot, '  '.join('%s=%s' % (k[:40], v) for k, v in d.items())))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
