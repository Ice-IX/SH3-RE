"""StateMachineCtl.act whole-file rebuild: compile the seven TUs, StdAfx.cpp (PCH) and
Placeholder1.cpp (silenthunter3/src/StateMachineCtl), link them with Kernel.lib, generated
property.lib/StateMachine.lib/Utils.lib, msvcprt.lib and the VC7.1 CRT
(re/layouts/statemachinectl.py), and compare with the Steam StateMachineCtl.act
(docs/statemachinectl.md).

State (2026-10-28, second pass): MATCH_MIN annotated functions match (sh3match).  The relinked
file has the original size, section table (RVAs, raw sizes, .text/.data virtual sizes), import
directory (DLL order, IAT positions, every imported name with its hint), .CRT$XCU table and the
whole Rich header (Import0 225: Placeholder1.cpp's dead function supplies the two phantom
Kernel.dll imports).  The residue (RESIDUE_MAX bytes) is emission order inside the objects, the ICF
survivors of the two std::map instances and the hint/name (load) order.  test_byte_identical is
an expected failure.

Run: python -m pytest re/tests/test_relink_statemachinectl.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import re
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'statemachinectl.py')
ORIGINAL = r'E:\SH3\vanilla\steam\StateMachineCtl.act'
PROJECT = r'E:\SH3\src\silenthunter_root\silenthunter3\src\StateMachineCtl'
TUS = [os.path.join(PROJECT, f) for f in ('FakeActionCtl.cpp', 'StateMachineCtl.cpp', 'VarActions.cpp',
                                          'SMActionInst.cpp', 'AnimActions.cpp', 'StateMachineWrapper.cpp')]
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
MATCH_MIN = 151                         # of 158 (FakeActionCtl 36/38, StateMachineCtl 10/11, VarActions 10/10,
                                        # SMActionInst 30/32, AnimActions 17/17, StateMachineWrapper 48/50)
RESIDUE_MAX = 23644                     # differing bytes (relink.py; 2026-11-04: StateMachineClass name passed at the definition (codegen-recipes item 28, a source fact) moves two ICF survivors, +658 until refit; 22,986 before)
IMPORT0_MISSING = 0                     # Rich Import0: 225 (Placeholder1.cpp: two Kernel phantoms)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or StateMachineCtl.act missing')
class TestStateMachineCtlRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('statemachinectl_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'StateMachineCtl.act')

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        return [i for i in range(min(len(a), len(b))) if a[i] != b[i]], len(a) - len(b)

    def test_link_succeeds(self):
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    @unittest.expectedFailure   # see the module docstring
    def test_byte_identical(self):
        self.assertEqual(open(ORIGINAL, 'rb').read(), open(self.rebuilt, 'rb').read())

    def test_residue_bounded(self):
        diffs, delta = self._diffs()
        self.assertEqual(delta, 0, self.log)
        self.assertLessEqual(len(diffs), RESIDUE_MAX, self.log)

    def test_function_matches(self):
        total = 0
        for tu in TUS:
            out = subprocess.run([sys.executable, os.path.join(RE, 'tools', 'sh3match.py'), tu],
                                 capture_output=True, text=True).stdout
            m = re.search(r': (\d+)/(\d+) annotated functions match', out)
            self.assertTrue(m, out)
            total += int(m.group(1))
        self.assertGreaterEqual(total, MATCH_MIN)

    def test_headers_imports(self):
        """Rich header (Import0 count aside), PE header offset, section table, .data virtual size,
        .CRT$XCU slots, import directory (DLL order, IAT positions, names with hints)."""
        import pefile
        a = pefile.PE(ORIGINAL)
        b = pefile.PE(self.rebuilt)
        ra, rb = a.parse_rich_header()['values'], b.parse_rich_header()['values']
        self.assertEqual(ra[0::2], rb[0::2])
        for i in range(0, len(ra), 2):
            if ra[i] == 0x10000:            # 1/0: Import0
                self.assertEqual(ra[i + 1] - rb[i + 1], IMPORT0_MISSING)
            else:
                self.assertEqual(ra[i + 1], rb[i + 1])
        self.assertEqual(a.DOS_HEADER.e_lfanew, b.DOS_HEADER.e_lfanew)
        sec = lambda pe: [(s.Name, s.VirtualAddress, s.SizeOfRawData) for s in pe.sections]
        self.assertEqual(sec(a), sec(b))
        vs = lambda pe: [s.Misc_VirtualSize for s in pe.sections if s.Name.startswith((b'.text', b'.data'))]
        self.assertEqual(vs(a), vs(b))
        xcu = lambda pe: [pe.get_dword_at_rva(0x9004 + 4 * i) != 0 for i in range(12)]
        self.assertEqual(xcu(a), xcu(b))
        self.assertEqual([d.dll for d in a.DIRECTORY_ENTRY_IMPORT], [d.dll for d in b.DIRECTORY_ENTRY_IMPORT])
        for da, db in zip(a.DIRECTORY_ENTRY_IMPORT, b.DIRECTORY_ENTRY_IMPORT):
            self.assertEqual(da.struct.FirstThunk, db.struct.FirstThunk, da.dll)
            self.assertEqual(sorted((i.name, i.hint) for i in da.imports),
                             sorted((i.name, i.hint) for i in db.imports), da.dll)


if __name__ == '__main__':
    unittest.main()
