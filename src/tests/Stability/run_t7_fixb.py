r"""run_t7_fixb.py: the T7 emulator cases of round 2's slice "fix_b" (t7cases_fixb.py), run as run_t7.py runs its own
(docs/modernization/TEST_PLAN.md section 8; the method: t7emu.py, the checks: run_t7.run_case).

Usage: python run_t7_fixb.py [--img DIR] [--exe SH3EXE] [--only NAME,...] [--vs2022]
The same options and exit status as run_t7.py; only the case list differs.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_t7  # noqa: E402  (thistree first)
import t7cases  # noqa: E402
import t7cases_fixb  # noqa: E402

if __name__ == '__main__':
    import glob, importlib
    part = os.environ.get('FIXB_PART')     # (one part only: t7cases_fixb_<FIXB_PART>.py, while the parts are written)
    for _m in sorted(glob.glob(os.path.join(HERE, 't7cases_fixb_*.py'))):     # (the other parts add to t7cases_fixb.CASES)
        if not part or _m.endswith('_%s.py' % part):
            importlib.import_module(os.path.splitext(os.path.basename(_m))[0])
    t7cases.CASES = t7cases_fixb.CASES
    sys.exit(run_t7.main())
