r"""run_coverage.py [--vs2022] [--no-write]: run_all's row of the T4 coverage report (TEST_PLAN.md section 6).

1. Self-test of the merger on fixtures\coverage\ (status files of other lists, made up): a switches list missing
   an entry and holding an unknown id, a cp file with an unknown status, a `test` row without `where` and a reason
   row without its reason, a short line, a CRLF mod file; each must be reported, and the formats file (an entry
   with two rows) must count as `test`.
2. re/tools/test_coverage.py check on the real status\*.tsv: every file well formed, every entry of a list with a
   known entry set has a row, CHECKLIST.md regenerated, one summary line per list.  `open` entries pass; a missing
   or malformed entry fails.
--vs2022 is accepted and ignored (the report does not depend on the toolchain).
"""
import io
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', '..', 're', 'tools'))
import test_coverage  # noqa: E402

EXPECT = [
    'FAIL switches: entry AftReloadDragSlot has no row',
    'FAIL switches: row id NotASwitch is not an entry of the list',
    "unknown status 'done'",
    'status test without `where`',
    'status reason without the reason',
    '3 columns (4 expected)',
    'mod.tsv: CR line endings',
    'formats 1: 0 differential, 0 invariant, 1 test',
]


def selftest():
    saved = test_coverage.STATUS_DIR
    test_coverage.STATUS_DIR = os.path.join(HERE, 'fixtures', 'coverage')
    out = io.StringIO()
    try:
        rc = test_coverage.check(write=False, out=out)
    finally:
        test_coverage.STATUS_DIR = saved
    text = out.getvalue()
    missing = [e for e in EXPECT if e not in text]
    ok = rc == 1 and not missing
    print('merger self-test: %s' % ('PASS' if ok else 'FAIL'))
    if not ok:
        print(text)
        for e in missing:
            print('  not reported: %s' % e)
    return ok


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a != '--vs2022']
    ok = selftest()
    rc = test_coverage.main(['check'] + args)
    sys.exit(0 if ok and rc == 0 else 1)
