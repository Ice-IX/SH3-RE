r"""run_view_checks.py: the two static foreign-view checks of STAGE3C_WORKPLAN section 13 (X3 round 6).

  * vs/classid_casts.py --check: every lookup by class ID (FindByID(0, ID, ..), FindSubObjectByID, HFindByID,
    SimFindCtl, ShipFind, ...) and every IsKindOf(ID) test whose result is cast to a type that is neither that class
    nor one of its bases must have a triage row in docs/modernization/X64_CLASSID_CASTS.tsv;
  * vs/view_structs.py --check: every candidate view struct (sh3.exe's *_decls.h / *_ext.h, structs that say "view"
    or name another module, pad-first structs, local structs a member / parameter is cast to, class names declared
    in two modules, run_views.py's FOREIGN / FOREIGN_VIRTUAL views) must have an inventory row with a check in
    docs/modernization/X64_VIEW_STRUCTS.tsv.
Both read the sources only (no compiler): toolchain-independent, run once by run_all ('both').  The views they tie to
their owners on x86 and x64 are compiled and compared by layout/run_views.py (the 'layout views' suite).
Exit status 0 = no new unexplained hit.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))


def main():
    fails = 0
    for script in ('classid_casts.py', 'view_structs.py'):
        r = subprocess.run([sys.executable, '-I', os.path.join(REPO, 'vs', script), '--check'])
        print('%s: %s' % (script, 'passed' if r.returncode == 0 else 'FAILED'))
        fails += r.returncode != 0
    print('view checks: %s' % ('passed' if not fails else 'FAILED (%d)' % fails))
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
