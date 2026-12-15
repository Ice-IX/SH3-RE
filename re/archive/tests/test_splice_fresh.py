"""Self-healing splice reports (tools/splice_fresh.py).

The hybrid relinks splice the functions their TUs' progress reports mark MATCH; re/progress is
generated and not under git.  A missing report must be regenerated before splicing, so the relink
reaches the same residue.  The test copies EnvSim's reports into a private SH3MATCH_PROGRESS,
deletes one, relinks the EnvSim hybrid there, and compares with the full set.

Run: python -m unittest E:/SH3/re/tests/test_splice_fresh.py -v
Environment: RELINK_TMP / RELINK_KEEP (scratch directories, see relinktmp.py); the test sets
SH3MATCH_PROGRESS for its relink.py child processes.
"""
import os
import re
import shutil
import subprocess
import sys
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))
import relinktmp  # noqa: E402
import splice_fresh  # noqa: E402

LAYOUT = os.path.join(RE, 'layouts', 'envsim.py')
PROGRESS = os.path.join(RE, 'progress')
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src\EnvSim'
VICTIM = 'Moon'


def relink(progress, out):
    env = dict(os.environ, SH3MATCH_PROGRESS=progress)
    r = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'relink.py'), LAYOUT, '--out', out],
                       capture_output=True, text=True, errors='replace', env=env)
    m = re.findall(r'(\d+) differing bytes', r.stdout)
    n = re.findall(r'es_splice: (\d+) functions spliced', r.stdout)
    return (int(m[-1]) if m else None), (int(n[-1]) if n else None), r.stdout


@unittest.skipUnless(os.path.isdir(os.path.join(PROGRESS, 'envsim')) and os.path.isdir(SRC),
                     'EnvSim reports or sources missing')
class SpliceFresh(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = relinktmp.mkdtemp('splice_fresh_')
        cls.full = os.path.join(cls.tmp, 'full')
        cls.part = os.path.join(cls.tmp, 'part')
        for d in (cls.full, cls.part):
            shutil.copytree(os.path.join(PROGRESS, 'envsim'), os.path.join(d, 'envsim'),
                            ignore=shutil.ignore_patterns('*.obj'))
            # the copies are "now": make them as new as the sources so nothing else counts as stale
            for root, _, files in os.walk(d):
                for f in files:
                    os.utime(os.path.join(root, f))
        cls.victim = splice_fresh.report_path('envsim', os.path.join(SRC, VICTIM + '.cpp')).replace(
            PROGRESS, cls.part)
        os.remove(cls.victim)
        cls.res_full = relink(cls.full, os.path.join(cls.tmp, 'out_full'))
        cls.res_part = relink(cls.part, os.path.join(cls.tmp, 'out_part'))

    def test_report_regenerated(self):
        self.assertTrue(os.path.exists(self.victim), self.res_part[2][-1500:])
        self.assertIn('splice_fresh: re-verified %s.cpp' % VICTIM, self.res_part[2])

    def test_same_residue_and_splices(self):
        self.assertIsNotNone(self.res_full[0], self.res_full[2][-1500:])
        self.assertEqual(self.res_part[:2], self.res_full[:2])

    def test_staleness_rules(self):
        cpp = os.path.join(SRC, VICTIM + '.cpp')
        rp = splice_fresh.report_path('envsim', cpp)
        self.assertTrue(rp.endswith(os.path.join('EnvSim', VICTIM + '.json')))
        self.assertTrue(splice_fresh.report_path('sh3sim', cpp, ltcg=True).endswith('.ltcg.json'))
        old = os.environ.get('SH3MATCH_PROGRESS')
        self.assertGreater(splice_fresh._headers_newest(cpp), 0)


if __name__ == '__main__':
    unittest.main()
