r"""experiments/c2probe/c2origin.py: which c2 pass created each IL temp (c2-internals.md "Where temps come from").

On a small probe:
* an int member compared twice (`a == 1 || a == 2`) is a value-numbering CSE temp (kind-15 pool) that the colourer
  takes as a candidate (CAND);
* a float member pushed twice (`GF(f, f)`) gets no CSE: both loads are lowering operand temps (local allocator),
  none of them a candidate.

Needs cl.exe / c2.dll 13.10.3077 at E:\tools\vc71 (skipped otherwise); a few seconds.

Run: python -m pytest re/tests/test_c2origin.py
"""
import os
import shutil
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'experiments', 'c2probe'))

PROBE = r'''void G(int); void GF(float, float);
struct T { int pad; int a; float f; void S1(); void S2(); };
void T::S1() { if (a == 1 || a == 2) G(0); }
void T::S2() { GF(f, f); }
'''


@unittest.skipUnless(os.path.exists(r'E:\tools\vc71\bin\c2.dll'), 'no vc71 toolchain')
class Probe(unittest.TestCase):
    def test_origins(self):
        import c2origin
        d = tempfile.mkdtemp(prefix='c2origin_')
        src = os.path.join(d, 'p.cpp')
        open(src, 'w').write(PROBE)
        try:
            rc, t = c2origin.trace(src, allkinds=True)
        finally:
            shutil.rmtree(d, ignore_errors=True)
        self.assertEqual(rc, 0)
        s1 = t.report('?S1@T@@')
        s2 = t.report('?S2@T@@')
        self.assertTrue(any('VN 107637f3 expr temp (CSE)' in l and l.endswith('CAND') for l in s1), s1)
        low = [l for l in s2 if 'lowering operand temp' in l]
        self.assertGreaterEqual(len(low), 2, s2)
        self.assertFalse(any(l.lstrip().startswith('t') and l.endswith('CAND') for l in s2), s2)


if __name__ == '__main__':
    unittest.main()
