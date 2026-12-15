"""tools/opread.py: the argument-slot / member read comparison (parC2 pass).  Synthetic code: parC's
CSubTargeting::Init bug shape (ours tests the 1st argument, sh3.exe the 2nd after `sub esp,8 / push
ebp`) must be flagged; the same reads under another frame size, other registers and a deferred
cdecl cleanup must not.

Run: python -m pytest re/tests/test_opread.py"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import opread  # noqa: E402


def walk(code, base=0x401000):
    return opread.Walker(bytes(code), base, lambda ins, off: None, lambda a: 'G:%x' % a,
                         lambda a: False).walk()


# sub esp,8 / push ebp / mov ecx,[esp+K] / test ecx,ecx / je +1 / pop ebp / add esp,8 / ret 8
def init_shape(k, frame=8, reg=0x4c):
    return [0x83, 0xec, frame, 0x55, 0x8b, reg, 0x24, k, 0x85, 0xc9, 0x74, 0x00,
            0x5d, 0x83, 0xc4, frame, 0xc2, 0x08, 0x00]


class TestOpread(unittest.TestCase):
    def test_wrong_argument_flagged(self):
        ours = walk(init_shape(0x10, 0))        # frame 0: [esp+0x10] after push ebp = entry +0xc = arg2
        orig = walk(init_shape(0x14))           # frame 8: [esp+0x14] = entry +0x8 = arg1
        self.assertEqual(set(orig.args), {'arg1'})
        self.assertEqual(set(ours.args), {'arg2'})
        res = opread.compare(ours, orig)
        self.assertIsNotNone(res['args'])
        self.assertTrue(res['score'] >= 10)
        ours = walk(init_shape(0x08, 0))        # ours reading arg0 (entry +4)
        self.assertEqual(set(ours.args), {'arg0'})
        self.assertIsNotNone(opread.compare(ours, orig)['args'])

    def test_same_argument_other_frame_clean(self):
        ours = walk(init_shape(0x0c + 4, 4))    # frame 4: entry +8 = arg1
        orig = walk(init_shape(0x14))
        res = opread.compare(ours, orig)
        self.assertIsNone(res['args'])
        self.assertEqual(res['score'], 0)

    def test_deferred_cdecl_cleanup(self):
        # push 1 / call A / push 2 / call B / add esp,8 / mov eax,[esp+4] / ret
        code = [0x6a, 0x01, 0xe8, 0, 0, 0, 0, 0x6a, 0x02, 0xe8, 0, 0, 0, 0, 0x83, 0xc4, 0x08,
                0x8b, 0x44, 0x24, 0x04, 0xc3]
        w = walk(code)
        self.assertEqual(set(w.args), {'arg0'})

    def test_member_reads_through_this(self):
        # mov eax,[ecx+0x10] / mov edx,[eax+4] / cmp edx,[esp+4] / ret 4
        code = [0x8b, 0x41, 0x10, 0x8b, 0x50, 0x04, 0x3b, 0x54, 0x24, 0x04, 0xc2, 0x04, 0x00]
        w = walk(code)
        self.assertIn('this->+0x10:4', w.reads)
        self.assertIn('this->+0x10->+0x4:4', w.reads)
        cmps = [e for e in w.events if e[0] == 'cmp']
        self.assertEqual(cmps[0][2], ('this->+0x10->+0x4', 'arg0'))


if __name__ == '__main__':
    unittest.main()
