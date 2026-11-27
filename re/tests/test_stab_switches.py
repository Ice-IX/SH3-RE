"""The category B switches agree across the code, the shipped ini and the list.

Each category B fix (docs/stability/GAMEPLAY_FIXES.md) is gated by `STAB_SWITCH(Name, default)` in the sources
(Stability/Stability.h).  The same name must carry the same default everywhere: in every source file that
declares it, in the "Default" column of the list's summary table, and as `Name=default` in the [Stability]
section of dist/communitypatches.ini.  Every switch of the table exists in the code.

Run: python -m pytest re/tests/test_stab_switches.py
"""
import configparser
import os
import re
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, 'src', 'silenthunter_root', 'silenthunter3', 'src')
LIST = os.path.join(ROOT, 'docs', 'stability', 'GAMEPLAY_FIXES.md')
INI = os.path.join(ROOT, 'dist', 'communitypatches.ini')
SWITCH = re.compile(r'^\s*STAB_SWITCH\(\s*(\w+)\s*,\s*([01])\s*\)', re.M)
ROW = re.compile(r'^\| \[([^\]]+)\]\(#[^)]*\) \|.*\| `\[Stability\] (\w+)` \| ([01]) \|\s*$', re.M)


def code_switches():
    found = {}
    for d, _, files in os.walk(SRC):
        for f in files:
            if f.lower().endswith(('.cpp', '.c', '.h', '.hpp', '.inl')):
                p = os.path.join(d, f)
                text = open(p, encoding='latin-1').read()
                if 'STAB_SWITCH' not in text:
                    continue
                for m in SWITCH.finditer(text):
                    found.setdefault(m.group(1), []).append((os.path.relpath(p, SRC), int(m.group(2))))
    found.pop('Name', None)         # Stability.h's own documentation
    return found


def table_switches():
    text = open(LIST, encoding='utf-8').read()
    return {m.group(2): (m.group(1), int(m.group(3))) for m in ROW.finditer(text)}


def ini_switches():
    cp = configparser.ConfigParser(interpolation=None, strict=False)
    cp.optionxform = str
    cp.read(INI, encoding='utf-8')
    return {k: v for k, v in cp['Stability'].items() if k != 'Enabled'}


class TestStabSwitches(unittest.TestCase):
    def test_one_default_per_switch_in_code(self):
        for name, uses in code_switches().items():
            self.assertEqual(len({d for _, d in uses}), 1, '%s: different defaults in %s' % (name, uses))

    def test_code_matches_list(self):
        table = table_switches()
        for name, uses in code_switches().items():
            self.assertIn(name, table, '%s (%s) is not in the summary table of GAMEPLAY_FIXES.md' % (name, uses[0][0]))
            self.assertEqual(uses[0][1], table[name][1], '%s: code default %d, list default %d (%s)'
                             % (name, uses[0][1], table[name][1], table[name][0]))

    def test_every_listed_switch_is_in_code(self):
        code = code_switches()
        missing = sorted('%s (%s)' % (n, e) for n, (e, _) in table_switches().items() if n not in code)
        self.assertEqual(missing, [], 'switches of GAMEPLAY_FIXES.md without a STAB_SWITCH in the sources')

    def test_ini_matches_list(self):
        table, ini = table_switches(), ini_switches()
        self.assertEqual(sorted(set(ini) - set(table)), [], '[Stability] keys that are not in the list')
        for name, (eid, d) in table.items():
            self.assertIn(name, ini, '%s (%s) missing from [Stability] of dist/communitypatches.ini' % (name, eid))
            self.assertEqual(ini[name].strip(), str(d), '%s: ini %s, list %d' % (name, ini[name], d))


if __name__ == '__main__':
    unittest.main()
