"""Whole-file rebuild of StateMachine.dll from source: compile StateMachine.cpp and Placeholder.cpp (silenthunter3/src/StateMachine), link them with the
import libraries and the VC7.1 CRT (re/layouts/statemachine.py) and compare with the shipped
DLL (docs/statemachine.md).

State (2026-10-28, round 5): 421 differing bytes.  Same size, headers and Rich header
identical, 73 of 74 annotated functions match (ReadString now matches), every function of
StateMachine.obj at its original address.  What is left: two link-time ICF survivors (the vector<T*>::push_back and _Xlen fold groups keep a different
copy), which move a few STL functions.
test_byte_identical is an expected failure; test_residue_bounded guards the residue.

Run: python -m pytest re/tests/test_relink_statemachine.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71).
"""
import io
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'statemachine.py')
ORIGINAL = r'E:\SH3\GWX\StateMachine.dll'
RESIDUE = 421     # differing bytes of the current rebuild
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or StateMachine.dll missing')
class TestStateMachineRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = os.path.join(r'E:\SH3\build\relink', 'test_statemachine_relink')   # fixed dir, reused: no %TEMP% growth
        os.makedirs(cls.out, exist_ok=True)
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'StateMachine.dll')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(len(a), len(b), self.log)
        self.assertEqual(sum(1 for x, y in zip(a, b) if x != y), 0, self.log)
        self.assertEqual(self.rc, 0, self.log)


    def test_residue_bounded(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(len(a), len(b), self.log)
        diffs = sum(1 for x, y in zip(a, b) if x != y)
        self.assertLessEqual(diffs, RESIDUE, self.log)


if __name__ == '__main__':
    unittest.main()
