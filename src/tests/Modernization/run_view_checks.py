r"""run_view_checks.py: the static foreign-view checks of STAGE3C_WORKPLAN sections 13 and 14 (X3 round 6).

  * vs/classid_casts.py --check: every lookup by class ID (FindByID(0, ID, ..), FindSubObjectByID, HFindByID,
    SimFindCtl, ShipFind, ...) and every IsKindOf(ID) test whose result is cast to a type that is neither that class
    nor one of its bases must have a triage row in docs/modernization/X64_CLASSID_CASTS.tsv;
  * vs/view_structs.py --check: every candidate view struct (sh3.exe's *_decls.h / *_ext.h, structs that say "view"
    or name another module, pad-first structs, local structs a member / parameter is cast to, class names declared
    in two modules, run_views.py's FOREIGN / FOREIGN_VIRTUAL views) must have an inventory row with a check in
    docs/modernization/X64_VIEW_STRUCTS.tsv;
  * vs/union_views.py --check (section 14): every union member that covers part of a pointer of another member of
    the same union on x64 (and no pointer or a whole one on x86) must have a bug / safe row in
    docs/modernization/X64_UNION_VIEWS.tsv.
The first two read the sources only (no compiler); union_views.py compiles a TU per union-bearing header with the
VS2022 x86 and x64 compilers (/Zs, layout reports).  Toolchain-independent, run once by run_all ('both').  The views
the first two tie to their owners on x86 and x64 are compiled and compared by layout/run_views.py (the 'layout views'
suite).  Exit status 0 = no new unexplained hit.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))


def main():
    fails = 0
    for script in ('classid_casts.py', 'view_structs.py', 'union_views.py'):
        r = subprocess.run([sys.executable, '-I', os.path.join(REPO, 'vs', script), '--check'])
        print('%s: %s' % (script, 'passed' if r.returncode == 0 else 'FAILED'))
        fails += r.returncode != 0
    print('view checks: %s' % ('passed' if not fails else 'FAILED (%d)' % fails))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
