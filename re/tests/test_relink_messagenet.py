"""Whole-file rebuild of MessageNet.dll from source: compile StdAfx.cpp (/Yc), MessageNet.cpp,
IDManager.cpp, Message.cpp, DefaultIDManager.cpp and Placeholder2.cpp (silenthunter3/src/MessageNet), link
them with the generated SHLWAPI import library, msvcprt.lib (build/implib) and the VC7.1 CRT
(re/layouts/messagenet.py), and compare the result with the shipped DLL
(docs/messagenet.md).

Takes a few seconds.  Skipped when the toolchain or the original DLL is missing.

RESIDUE (see docs/messagenet.md, "Status"): test_byte_identical is an expected failure;
test_residue_bound pins the remaining difference so that regressions are caught.

Run: python -m pytest re/tests/test_relink_messagenet.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, see relinktmp.py).
"""
import os as _os, sys as _sys; _sys.path.insert(0, _os.path.dirname(_os.path.abspath(__file__)))  # noqa: E401
import relinktmp  # noqa: E402
import io
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(RE, 'tools'))

LAYOUT = os.path.join(RE, 'layouts', 'messagenet.py')
ORIGINAL = r'E:\SH3\GWX\MessageNet.dll'
LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')

# The residue (2026-10-28, fifth pass): 7463 differing bytes in all (13422 before Message.obj's
# plain .rdata constants put .rdata/.edata back in place), from the not yet matching emission
# order inside Message.obj (in-place ??_E, head-node _Buynode()), the CMessenger::Update register
# choice in its second loop (size now right) and the StdAfx.obj tail.
# Pinned by:
MAX_DIFFS = 7463
# code that must already be identical, ignoring relocated fields and rel32 calls/jumps
# that leave the range: MessageNet.obj and IDManager.obj up to ResetWorld's predecessor.
# At 0x10002960 the original has no ??_GCIDManager (ICF keeps DefaultIDManager.obj's
# identical TIDManager copy; this link keeps IDManager.obj's).
EXACT_CODE = (0x10001000, 0x10002960)


@unittest.skipUnless(os.path.exists(ORIGINAL) and os.path.exists(LINK), 'toolchain or MessageNet.dll missing')
class TestMessageNetRebuild(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import relink
        cls.out = relinktmp.mkdtemp('mn_relink_')
        buf = io.StringIO()
        old = sys.stdout
        sys.stdout = buf
        try:
            cls.rc = relink.main([LAYOUT, '--out', cls.out])
        finally:
            sys.stdout = old
        cls.log = buf.getvalue()
        cls.rebuilt = os.path.join(cls.out, 'MessageNet.dll')

    def test_link_succeeds(self):
        self.assertIn(self.rc, (0, 2), self.log)
        self.assertTrue(os.path.exists(self.rebuilt), self.log)

    def _diffs(self):
        a = open(ORIGINAL, 'rb').read()
        b = open(self.rebuilt, 'rb').read()
        self.assertEqual(len(a), len(b), self.log)
        return a, [i for i, (x, y) in enumerate(zip(a, b)) if x != y]

    @unittest.expectedFailure   # see RESIDUE in the module docstring
    def test_byte_identical(self):
        a, diffs = self._diffs()
        self.assertEqual(len(diffs), 0, self.log)
        self.assertEqual(self.rc, 0, self.log)

    def test_residue_bound(self):
        """Same size, at most MAX_DIFFS differing bytes."""
        a, diffs = self._diffs()
        self.assertLessEqual(len(diffs), MAX_DIFFS, self.log)

    def test_exact_code(self):
        """EXACT_CODE is instruction-for-instruction identical (relocated fields and rel32
        branches to targets outside the range excepted)."""
        import capstone
        import pefile
        imgs, rel = [], set()
        for path in (ORIGINAL, self.rebuilt):
            pe = pefile.PE(path)
            imgs.append(pe.get_memory_mapped_image())
            for blk in pe.DIRECTORY_ENTRY_BASERELOC:
                for e in blk.entries:
                    if e.type == 3:
                        rel.update(range(e.rva, e.rva + 4))
        lo, hi = EXACT_CODE[0] - 0x10000000, EXACT_CODE[1] - 0x10000000
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        bad = []
        for x in md.disasm(bytes(imgs[0][lo:hi]), lo):
            span = range(x.address, x.address + x.size)
            if all(i in rel or imgs[0][i] == imgs[1][i] for i in span):
                continue
            if x.size == 5 and x.bytes[0] in (0xE8, 0xE9):
                t = x.address + 5 + int.from_bytes(x.bytes[1:], 'little', signed=True)
                if not lo <= t < hi:
                    continue
            bad.append(hex(x.address + 0x10000000))
        self.assertEqual(bad[:20], [], self.log)


if __name__ == '__main__':
    unittest.main()
