"""T7 checklist status of the stability work (docs/modernization/TEST_PLAN.md section 8) is complete and well formed.

src/tests/invariants/status/switches.tsv: one or more rows per switch of docs/stability/GAMEPLAY_FIXES.md (the
`[Stability]` switches of its summary table and the `[Stiebler]` fix switches named there).
src/tests/invariants/status/fixes.tsv: one or more rows per row of docs/stability/FIX_STATUS.md.
Every row: id, status (differential / invariant / test / reason / open), where, note; a `reason` row has a note, a
differential / invariant / test row names its test (`where`), and that file exists.

Run: python -m pytest re/tests/test_t7_status.py
"""
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
STATUS = os.path.join(ROOT, 'src', 'tests', 'invariants', 'status')
GF = os.path.join(ROOT, 'docs', 'stability', 'GAMEPLAY_FIXES.md')
FS = os.path.join(ROOT, 'docs', 'stability', 'FIX_STATUS.md')
STATES = {'differential', 'invariant', 'test', 'reason', 'open'}
ROW = re.compile(r'^\| \[([^\]]+)\]\(#[^)]*\) \|.*\| `\[Stability\] (\w+)` \| ([01]) \|\s*$', re.M)


def read(name):
    path = os.path.join(STATUS, name)
    raw = open(path, 'rb').read()
    assert b'\r' not in raw, '%s: LF line ends expected' % name
    lines = raw.decode('utf-8').split('\n')
    assert lines[0] == 'id\tstatus\twhere\tnote', '%s: header' % name
    return [ln.split('\t') for ln in lines[1:] if ln]


def doc_switches():
    text = open(GF, encoding='utf-8').read()
    out = {m.group(2) for m in ROW.finditer(text)}
    for ln in text.splitlines():
        if ln.startswith('| [') and '[Stiebler]' in ln:
            out |= set(re.findall(r'`\[Stiebler\] (\w+)`', ln))
    return out


def doc_fixes():
    out = set()
    for ln in open(FS, encoding='utf-8').read().splitlines():
        if re.match(r'^\| [A-Za-z0-9]', ln) and not ln.startswith('| ID |'):
            out.add(ln.strip().strip('|').split('|')[0].strip())
    return out


class TestT7Status(unittest.TestCase):
    def check_rows(self, name, rows):
        for r in rows:
            self.assertEqual(len(r), 4, '%s: %r has not 4 columns' % (name, r))
            self.assertIn(r[1], STATES, '%s: %s: status %r' % (name, r[0], r[1]))
            if r[1] == 'reason':
                self.assertTrue(r[3].strip(), '%s: %s: a reason row needs its reason' % (name, r[0]))
            if r[1] in ('differential', 'invariant', 'test'):
                self.assertTrue(r[2].strip(), '%s: %s: %s without a test' % (name, r[0], r[1]))
                path = r[2].split()[0].split('::')[0]
                self.assertTrue(os.path.exists(os.path.join(ROOT, path)), '%s: %s: %s missing' % (name, r[0], path))

    def test_switches(self):
        rows = read('switches.tsv')
        self.check_rows('switches.tsv', rows)
        ids = {r[0] for r in rows}
        self.assertEqual(sorted(doc_switches() - ids), [], 'switches of GAMEPLAY_FIXES.md without a row')
        self.assertEqual(sorted(ids - doc_switches()), [], 'rows of no switch of GAMEPLAY_FIXES.md')

    def test_fixes(self):
        rows = read('fixes.tsv')
        self.check_rows('fixes.tsv', rows)
        ids = {r[0] for r in rows}
        self.assertEqual(sorted(doc_fixes() - ids), [], 'FIX_STATUS.md rows without a row')
        self.assertEqual(sorted(ids - doc_fixes()), [], 'rows of no FIX_STATUS.md entry')


if __name__ == '__main__':
    unittest.main()
