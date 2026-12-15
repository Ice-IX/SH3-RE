"""sh3commands_dis: function splitting comes from a capstone linear sweep, not raw 0xE8 bytes.

Key case: piece A (0x4d68f0-0x50ecb4).  The old splitter took the 16-aligned target of every
raw 0xE8 byte as a function start, so a stray E8 inside an instruction "started" functions at
0x4f65d0 and 0x4f7870 in the middle of CGameInfo Init 0x4f0c60; the chunk at 0x4f65d0 was then
decoded from a misaligned offset and printed nothing (hole 0x4f65d0..0x4f7870).

Run: python -m unittest E:/SH3/re/tests/test_sh3commands_dis.py -v
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import sh3commands_dis as D  # noqa: E402

HAVE_IMG = os.path.exists(D.IMG)
PIECE_A = (0x4d68f0, 0x50ecb4)
INIT = 0x4f0c60
HOLE = (0x4f65d0, 0x4f7870)


@unittest.skipUnless(HAVE_IMG, 'needs the vanilla sh3.exe image')
class PieceA(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        img = D.Image(D.IMG)
        cls.items, cls.starts = D.sweep(img, *PIECE_A)

    def test_hole_range_is_contiguous_code(self):
        # every byte of 0x4f65d0..0x4f7870 belongs to a decoded instruction, with no gaps
        cov = [it for it in self.items if it.address + it.size > HOLE[0] and it.address < HOLE[1]]
        self.assertTrue(cov)
        self.assertLessEqual(cov[0].address, HOLE[0])
        self.assertGreaterEqual(cov[-1].address + cov[-1].size, HOLE[1])
        for a, b in zip(cov, cov[1:]):
            self.assertEqual(a.address + a.size, b.address, 'gap/overlap at %#x' % a.address)
        self.assertFalse([it for it in cov if it.mnemonic in ('db', 'dd', 'int3')])
        # the old misaligned "function starts" are gone
        self.assertNotIn(HOLE[0], self.starts)
        self.assertNotIn(HOLE[1], self.starts)

    def test_init_is_one_function_spanning_the_hole(self):
        self.assertIn(INIT, self.starts)
        k = self.starts.index(INIT)
        nxt = self.starts[k + 1]
        self.assertGreaterEqual(nxt, HOLE[1])
        # the function ends with its epilogue + padding, next start is 16-aligned
        self.assertEqual(nxt % 16, 0)

    def test_starts_are_instruction_boundaries(self):
        bound = {it.address for it in self.items if it.mnemonic not in ('db', 'dd')}
        self.assertFalse([hex(s) for s in self.starts if s not in bound])

    def test_listing_has_no_empty_function(self):
        import contextlib
        import io
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            D.main(['%x' % INIT, '%x' % 0x4f8d70])
        out = buf.getvalue()
        self.assertIn('\n==== 004f0c60 (', out)
        self.assertIn('  004f65d', out)
        self.assertIn('  004f786', out)
        self.assertNotIn('\n==== 004f65d0', out)


if __name__ == '__main__':
    unittest.main()
