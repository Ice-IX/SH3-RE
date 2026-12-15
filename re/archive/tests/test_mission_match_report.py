"""mission_match.py must not write into the progress tree (2026-10-28).

mission_match.py and sh3match.py used to write the same re/progress/<image>/<tu>.json, so the
tool run last won; mission_match's binding of body-less markers then produced a false CONFLICT
in progress.py (0x4bb720, MisUnitsConfig.cpp).  mission_match now writes below
MISSION_MATCH_DIR; the progress tree belongs to sh3match.py alone.

Run: python -m unittest tests.test_mission_match_report -v   (from E:\\SH3\\re)
"""
import io
import os
import shutil
import sys
import unittest
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import mission_match as mm  # noqa: E402
import sh3match as sm  # noqa: E402

TU = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Mission\PlatformsInfo.cpp'
HAVE_REAL = (os.path.exists(TU) and os.path.exists(sm.IMAGES['sh3exe'])
             and os.path.exists(os.path.join(sm.VC, 'bin', 'cl.exe')))
SCRATCH = r'E:\SH3\build\tmp\test_mission_match_report'


class ReportDir(unittest.TestCase):
    def test_default_outside_progress(self):
        d = os.path.normcase(os.path.abspath(mm.report_dir('sh3exe', r'silenthunter3\src\Mission\X.cpp')))
        self.assertFalse(d.startswith(os.path.normcase(os.path.abspath(sm.PROGRESS))), d)

    def test_progress_root_refused(self):
        with self.assertRaises(ValueError):
            mm.report_dir('sh3exe', r'silenthunter3\src\Mission\X.cpp', root=sm.PROGRESS)
        with self.assertRaises(ValueError):
            mm.report_dir('sh3exe', r'a\X.cpp', root=os.path.join(sm.PROGRESS, 'sub'))


@unittest.skipUnless(HAVE_REAL, 'toolchain, sh3.exe or Mission source missing')
class RealRun(unittest.TestCase):
    def test_progress_json_untouched(self):
        tu = os.path.relpath(TU, os.path.join(sm.SRC_ROOT, 'silenthunter_root'))
        prog = os.path.join(sm.PROGRESS, 'sh3exe', os.path.dirname(tu),
                            os.path.splitext(os.path.basename(tu))[0] + '.json')
        before = open(prog, 'rb').read() if os.path.exists(prog) else None
        mtime = os.path.getmtime(prog) if before is not None else None
        old = mm.MISSION_MATCH_DIR
        mm.MISSION_MATCH_DIR = SCRATCH
        try:
            with redirect_stdout(io.StringIO()) as out:
                mm.main([TU])
            rep = os.path.join(SCRATCH, 'sh3exe', os.path.dirname(tu), 'PlatformsInfo.json')
            self.assertTrue(os.path.exists(rep), out.getvalue()[-500:])
            # fm_try.py parses the last stdout line as the summary
            self.assertIn('annotated functions match', out.getvalue().strip().splitlines()[-1])
        finally:
            mm.MISSION_MATCH_DIR = old
            shutil.rmtree(SCRATCH, ignore_errors=True)
        if before is None:
            self.assertFalse(os.path.exists(prog))
        else:
            self.assertEqual(open(prog, 'rb').read(), before)
            self.assertEqual(os.path.getmtime(prog), mtime)


if __name__ == '__main__':
    unittest.main()
