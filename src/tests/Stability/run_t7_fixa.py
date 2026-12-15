r"""run_t7_fixa.py: T7 emulator tests of the category A stability fixes of round 2's slice "fix_a" (COL, SIM, MP,
KRN, K-*, GD, GE, GC, GW-*, A2-SIM, A2-MP, A3-COL, A3-KES; docs/modernization/TEST_PLAN.md section 8).

The cases are in t7cases_fixa.py; the method and the checks are run_t7.py's (off = 1.4b with Enabled=0, Enabled=1 on
normal inputs = 1.4b, the trigger input from the FIX_STATUS row: no crash and the documented fallback).

Usage: python run_t7_fixa.py [--img DIR] [--exe SH3EXE] [--only NAME,...] [--vs2022]
--vs2022: as run_t7.py (the emulator compares the VC7.1 build with the original; nothing to run for VS2022).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_t7  # noqa: E402
import t7cases  # noqa: E402
import t7cases_fixa  # noqa: E402

run_t7.OUT = os.path.join(HERE, 'build', 't7fixa')

if __name__ == '__main__':
    t7cases.CASES = t7cases_fixa.CASES
    sys.exit(run_t7.main())
