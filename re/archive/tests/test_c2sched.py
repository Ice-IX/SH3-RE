r"""experiments/c2probe/c2sched.py: the list-scheduler trace (c2-internals.md "Instruction scheduler").

* squeeze() folds runs of stalled cycles into one line and keeps everything else;
* on a small probe (an int load next to an x87 chain) the trace has a REGION header, NODE lines with
  priorities and successor latencies, and CYC lines whose picks are the probe's instructions.

The probe run needs cl.exe / c2.dll 13.10.3077 at E:\tools\vc71 (skipped otherwise); a few seconds.

Run: python -m pytest re/tests/test_c2sched.py
"""
import os
import shutil
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'experiments', 'c2probe'))
import c2sched  # noqa: E402

PROBE = r'''struct S { int a, b; int f(int x); };
int S::f(int x) { int w = b; float t = (float)(a / 180 * 0.001) * (float)(x + 7); return (int)(t * w) * w; }
'''


class Squeeze(unittest.TestCase):
    def test_runs(self):
        out = ['REGION f 3 nodes', 'CYC 0   ready [#1:5:0:u0/0] => #1 (001 eax <- $1)',
               'CYC 1   ready [#2:5:9:u0/0] => stall', 'CYC 2   ready [#2:5:9:u0/0] => stall',
               'CYC 3   ready [#2:5:9:u0/0] => stall', 'CYC 4   ready [#2:5:9:u0/0] => #2 (00f  <- k4)']
        got = c2sched.squeeze(out)
        self.assertEqual(len(got), 4)
        self.assertTrue(got[2].startswith('CYC 1-3 ready'))
        self.assertTrue(got[2].endswith('(3 cycles)'))
        self.assertEqual(got[3], out[5])

    def test_single_stall_kept(self):
        out = ['CYC 1   ready [] => stall', 'CYC 2   ready [#1:1:2:u0/0] => #1 (010  <- k4)']
        self.assertEqual(c2sched.squeeze(out), out)


@unittest.skipUnless(os.path.exists(r'E:\tools\vc71\bin\c2.dll'), 'no vc71 toolchain')
class Probe(unittest.TestCase):
    def test_trace(self):
        d = tempfile.mkdtemp(prefix='c2sched_')
        src = os.path.join(d, 'p.cpp')
        open(src, 'w').write(PROBE)
        try:
            rc, out = c2sched.run(src, fn='?f@S@@', nodes=True)
        finally:
            shutil.rmtree(d, ignore_errors=True)
        self.assertEqual(rc, 0)
        self.assertTrue(any(l.startswith('REGION ?f@S@@') for l in out))
        self.assertTrue(any(l.startswith('WEIGHTS') and 'height<<10' in l for l in out))
        nodes = [l for l in out if l.lstrip().startswith('NODE')]
        self.assertTrue(nodes and all('->' in l for l in nodes))
        picks = [l for l in out if l.startswith('CYC') and 'stall' not in l]
        self.assertTrue(any('(056 ' in l for l in picks))     # the fild of the int conversion
        self.assertTrue(any('(00e ' in l for l in picks))     # the __ftol2 call


if __name__ == '__main__':
    unittest.main()
