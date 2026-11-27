"""sh3match: concurrent runs (same TEMP, same progress tree) give the same results as serial runs.

Concurrency hazards fixed in sh3match.py (2026-10-28):
  * the report was written as <tu>.json.<pid>.tmp + os.replace; on Windows os.replace fails with
    PermissionError while another process has the destination open (foreign_owners /
    known_function_starts read every report of the image), which killed the run (seen in a
    6-job full sweep: PageTorpedo.json).  Now: mkstemp + os.replace retried; readers retry too.
  * cl ran with the shared TEMP/TMP and the object lived in the progress tree; now every run gets
    its own scratch directory below SH3MATCH_TMP (default E:\\SH3\\build\\tmp) holding the object,
    cl's TMP/TEMP and (with /Zi) the .pdb, removed at exit.

Run: python -m unittest E:/SH3/re/tests/test_sh3match_concurrency.py -v
Everything goes below E:\\SH3\\build\\tmp\\t_sh3match_*.  (removed afterwards); the child sh3match
processes get TEMP/TMP, SH3MATCH_TMP, SH3MATCH_PROGRESS (a frozen copy of the sh3exe reports) and
SH3MATCH_REPORT_DIR there.  test_parallel runs up to four sh3match (cl) processes at once.
"""
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(os.path.dirname(HERE), 'tools')
sys.path.insert(0, TOOLS)

import sh3match  # noqa: E402

# the checkout sh3match itself works on (SH3_ROOT, default E:\SH3): a source of another checkout would be refused
SRC = os.path.join(sh3match.SRC_ROOT, 'silenthunter_root', 'silenthunter3', 'src')
TUS = [os.path.join(SRC, 'game', 'TerUtils.cpp'), os.path.join(SRC, 'sh3commands', 'InOutCmd', 'MenuCmd.cpp')]
HAVE_REAL = (all(os.path.exists(p) for p in TUS) and os.path.exists(sh3match.IMAGES['sh3exe'])
             and os.path.exists(os.path.join(sh3match.VC, 'bin', 'cl.exe')))
SCRATCH_ROOT = os.path.join(os.path.dirname(sh3match.SRC_ROOT), 'build', 'tmp')
LINE = re.compile(r'^(MATCH|DIFF) ')
TOTAL = re.compile(r': (\d+)/(\d+) annotated functions match')


class AtomicReport(unittest.TestCase):
    def setUp(self):
        os.makedirs(SCRATCH_ROOT, exist_ok=True)
        self.tmp = tempfile.mkdtemp(prefix='t_sh3match_atomic.', dir=SCRATCH_ROOT)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def test_replace_while_reader_has_it_open(self):
        path = os.path.join(self.tmp, 'X.json')
        sh3match.write_json_atomic(path, {'v': 1})
        f = open(path)          # a concurrent foreign_owners() reading the report
        threading.Timer(0.3, f.close).start()
        sh3match.write_json_atomic(path, {'v': 2})     # PermissionError until the reader closes
        self.assertEqual(sh3match.load_json(path), {'v': 2})
        self.assertEqual(os.listdir(self.tmp), ['X.json'])   # no temp file left behind

    def test_workdirs_unique(self):
        old = sh3match.TMP_ROOT
        sh3match.TMP_ROOT = self.tmp
        try:
            a, b = sh3match.make_workdir(), sh3match.make_workdir()
        finally:
            sh3match.TMP_ROOT = old
        self.assertNotEqual(a, b)
        self.assertTrue(a.startswith(self.tmp) and str(os.getpid()) in os.path.basename(a))


@unittest.skipUnless(HAVE_REAL, 'needs cl 13.10, sh3.exe.vanilla and the source tree')
class ParallelEqualsSerial(unittest.TestCase):
    """Two (and four) sh3match processes at once, sharing TEMP, the progress snapshot they read
    and the report tree they write, must print what serial runs print."""

    @classmethod
    def setUpClass(cls):
        os.makedirs(SCRATCH_ROOT, exist_ok=True)
        cls.root = tempfile.mkdtemp(prefix='t_sh3match_conc.', dir=SCRATCH_ROOT)
        # frozen copy of the sh3exe reports (other agents may rewrite the live ones meanwhile)
        cls.snap = os.path.join(cls.root, 'progress')
        live = os.path.join(sh3match.PROGRESS, 'sh3exe')
        for p in glob.glob(os.path.join(live, '**', '*.json'), recursive=True):
            d = os.path.join(cls.snap, 'sh3exe', os.path.relpath(p, live))
            os.makedirs(os.path.dirname(d), exist_ok=True)
            shutil.copyfile(p, d)
        cls.shared_temp = os.path.join(cls.root, 'temp')       # one TEMP for every process
        cls.scratch = os.path.join(cls.root, 'scratch')        # SH3MATCH_TMP
        os.makedirs(cls.shared_temp)
        os.makedirs(cls.scratch)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.root, ignore_errors=True)

    def start(self, cpp, report_dir):
        env = dict(os.environ, TEMP=self.shared_temp, TMP=self.shared_temp, SH3MATCH_TMP=self.scratch,
                   SH3MATCH_PROGRESS=self.snap, SH3MATCH_REPORT_DIR=report_dir)
        return subprocess.Popen([sys.executable, os.path.join(TOOLS, 'sh3match.py'), cpp], env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

    @staticmethod
    def result(p):
        out, err = p.communicate(timeout=600)
        m = TOTAL.search(out)
        if not m:
            raise AssertionError('sh3match failed:\n' + (out + err)[-2000:])
        return (int(m.group(1)), int(m.group(2))), [l for l in out.splitlines() if LINE.match(l)]

    def test_parallel(self):
        # serial reference, then the two TUs at once, then each TU twice at once
        rep = os.path.join(self.root, 'reports')
        serial = [self.result(self.start(c, rep)) for c in TUS]
        # two different TUs at once, writing into the same report tree
        par = [self.start(c, rep) for c in TUS]
        self.assertEqual([self.result(p) for p in par], serial)
        # and each TU twice at once (same report file, same object basename)
        par = [self.start(c, rep) for c in TUS for _ in range(2)]
        got = [self.result(p) for p in par]
        self.assertEqual(got, [serial[0], serial[0], serial[1], serial[1]])
        # every process cleaned up its scratch directory; no temp report left over
        self.assertEqual(os.listdir(self.scratch), [])
        left = [p for p in glob.glob(os.path.join(rep, '**', '*'), recursive=True)
                if os.path.isfile(p) and not p.endswith('.json')]
        self.assertEqual(left, [])
        for c, (cnt, lines) in zip(TUS, serial):
            tu = os.path.relpath(c, os.path.dirname(os.path.dirname(SRC)))
            r = sh3match.load_json(os.path.join(rep, 'sh3exe', os.path.splitext(tu)[0] + '.json'))
            self.assertEqual(sum(f.get('status') == 'MATCH' for f in r['functions']), cnt[0])


if __name__ == '__main__':
    unittest.main()
