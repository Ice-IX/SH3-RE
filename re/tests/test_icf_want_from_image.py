"""The standard /OPT:ICF survivor check (tools/icf_want_from_image.py, docs/link710-icf.md
"Standard check: every relinked image").

For each image the layout is relinked into a private scratch directory (relinktmp) and every fold
group of OUR link (live sections at one map address) is compared with the copy the ORIGINAL image
keeps (relocation-masked code search plus .reloc check, between anchors found exactly once).
Utils.dll and FileManager.dll keep the original's copy in every group; MessageNet.dll in every
group except the StdAfx.obj interface `operator=` group (docs/messagenet.md, "Fourth pass").

Run: python -m pytest re/tests/test_icf_want_from_image.py
Environment: SH3_VC71 (toolchain, default E:\\tools\\vc71); RELINK_TMP / RELINK_KEEP (scratch
directories, through icf_want_from_image's use of relinktmp).
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))
import icf_want_from_image as icfw  # noqa: E402

LINK = os.path.join(os.environ.get('SH3_VC71', r'E:\tools\vc71'), 'bin', 'link.exe')
# image -> members (one per group) of the fold groups known to keep another copy than the original
KNOWN_WRONG = {
    'utils': set(),
    'filemanager': set(),
    'messagenet': {'??4IIDManager@MsgNet@@QAEAAV01@ABV01@@Z'},
}


def _summary(r):
    import io
    buf = io.StringIO()
    icfw.report(r, False, buf)
    return buf.getvalue()[-4000:]


@unittest.skipUnless(os.path.exists(LINK), 'toolchain missing')
class TestIcfSurvivorsFromImage(unittest.TestCase):
    def check(self, name):
        if not os.path.exists(icfw.CONFIG[name]['image']):
            self.skipTest('%s missing' % icfw.CONFIG[name]['image'])
        r = icfw.audit(name)
        self.assertGreater(len(r['anchors']), 100, _summary(r))
        self.assertGreater(len(r['groups']), 5, _summary(r))
        wrong = [g for g in r['bad'] if not set(g['members']) & KNOWN_WRONG[name]]
        self.assertEqual(wrong, [], _summary(r))
        self.assertEqual(r['order'], [], _summary(r))
        # the known wrong groups are still wrong (tighten KNOWN_WRONG when one is fixed)
        for known in KNOWN_WRONG[name]:
            self.assertTrue(any(known in g['members'] for g in r['bad']), '%s: %s fixed?' % (name, known))

    def test_utils(self):
        self.check('utils')

    def test_messagenet(self):
        self.check('messagenet')

    def test_filemanager(self):
        self.check('filemanager')


if __name__ == '__main__':
    unittest.main()
