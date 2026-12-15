r"""experiments/c2probe/c2frame.py: the frame-group sort above 0x80 bytes (c2-internals.md "The group sort above
0x80 bytes").

* sortkey() is weight*1000/size with C division; kr_sort() is K&R's quicksort with c2's comparator: denser groups
  first, equal keys left to the partition (unstable), flagged groups last for an esp frame and first for an ebp frame;
* on a small probe with two buffers of equal key the trace has pre/post lists, the replay agrees with c2's own sort and
  the GROUP lines name the buffers at their final offsets.

The probe run needs cl.exe / c2.dll 13.10.3077 at E:\tools\vc71 (skipped otherwise); a few seconds.

Run: python -m pytest re/tests/test_c2frame.py
"""
import os
import shutil
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'experiments', 'c2probe'))
import c2frame  # noqa: E402


def g(i, size, weight, flag=0):
    return dict(id=i, size=size, weight=weight, key=c2frame.sortkey(weight, size), align=4, flag=flag)


class Sort(unittest.TestCase):
    def test_key(self):
        self.assertEqual(c2frame.sortkey(4, 256), 15)
        self.assertEqual(c2frame.sortkey(4, 260), 15)
        self.assertEqual(c2frame.sortkey(37, 10), 3700)
        self.assertEqual(c2frame.sortkey(-3, 2), -1500)

    def test_density_descending(self):
        v = [g(0, 4, 1), g(1, 4, 9), g(2, 256, 4), g(3, 12, 37)]
        self.assertEqual([x['id'] for x in c2frame.kr_sort(v, 0, 3)], [3, 1, 0, 2])

    def test_equal_keys_unstable(self):
        # PageLoadCareer Message's pre list: date (g13) and dirA (g14) share key 15 and come out reversed
        sizes = [(4, 6), (4, 6), (4, 2), (1, 4), (4, 31), (4, 9), (4, 3), (8, 6), (4, 9), (4, 4), (4, 4), (4, 6),
                 (4, 12), (256, 4), (260, 4), (260, 2), (1024, 20), (1024, 14), (1024, 8), (2048, 2)]
        v = [g(i, s, w) for i, (s, w) in enumerate(sizes)]
        ids = [x['id'] for x in c2frame.kr_sort(v, 3, len(v) - 1)]
        self.assertEqual(ids[3:], [4, 3, 12, 5, 8, 11, 9, 10, 7, 6, 16, 14, 13, 17, 18, 15, 19])

    def test_flag(self):
        v = [g(0, 4, 1, 1), g(1, 4, 9), g(2, 4, 3)]
        self.assertEqual([x['id'] for x in c2frame.kr_sort(v, 0, 2, 0)][-1], 0)
        self.assertEqual([x['id'] for x in c2frame.kr_sort(v, 0, 2, 1)][0], 0)


PROBE = r'''#include <string.h>
#include <stdio.h>
int f(const char* s, int n) {
    char a[256], b[260], c[1024];
    int i, r = 0;
    for (i = 0; i < n; i++) { sprintf(a, "%d", i); sprintf(b, "%s%d", s, i); r += strlen(a) + strlen(b); }
    sprintf(c, "%s", s); r += strlen(c);
    return r;
}
'''


@unittest.skipUnless(os.path.exists(r'E:\tools\vc71\bin\cl.exe'), 'needs cl 13.10.3077')
class Probe(unittest.TestCase):
    def test_probe(self):
        d = tempfile.mkdtemp(prefix='c2frame_')
        try:
            src = os.path.join(d, 'p.cpp')
            open(src, 'w').write(PROBE)
            rc, out = c2frame.trace(src, ['/O2'])
            self.assertEqual(rc, 0)
            self.assertTrue(any('sort simulation agrees' in l for l in out), out)
            self.assertFalse(any('DIFFERS' in l for l in out))
            groups = [l for l in out if l.startswith('  GROUP')]
            self.assertTrue(any('_a' in l for l in groups) and any('_c' in l for l in groups), groups)
        finally:
            shutil.rmtree(d, ignore_errors=True)


if __name__ == '__main__':
    unittest.main()
