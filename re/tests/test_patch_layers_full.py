"""GWX sh3.exe = H.sie V16B1 output + Stiebler4C + a selection of Tycho v3 + option
settings + 9 GWX-specific runs (tools/mkpatchlayers_full.py).  Skipped when the kits
are not present (the kit paths are mkpatchlayers_full's HSIE, GWX, STIEBLER and TYCHO).

Run: python -m pytest re/tests/test_patch_layers_full.py   (reads only; writes nothing)"""
import io
import os
import sys
import unittest
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import mkpatchlayers_full as m  # noqa: E402

INPUTS = (m.HSIE, m.GWX, m.STIEBLER, m.TYCHO)


@unittest.skipUnless(all(os.path.exists(p) for p in INPUTS), 'patch kits or images missing')
class PatchLayersFull(unittest.TestCase):
    def test_attribution(self):
        buf = io.StringIO()
        with redirect_stdout(buf):
            m.main([])
        out = buf.getvalue()
        self.assertIn('original-byte check mismatches: 0', out)
        self.assertIn('Remaining differences vs GWX: 9 runs, 119 bytes', out)

    def test_stiebler_bspatch_size(self):
        new = m.bspatch(open(m.HSIE, 'rb').read(), open(m.STIEBLER, 'rb').read())
        self.assertEqual(len(new), len(open(m.GWX, 'rb').read()))


if __name__ == '__main__':
    unittest.main()
