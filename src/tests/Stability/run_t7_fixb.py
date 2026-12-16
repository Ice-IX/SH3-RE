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

_run_case = run_t7.run_case


def run_case(pair, c):
    """run_t7.run_case, and the on-only cases of our community-patch options ('ova': None: code of ours with no 1.4b
    counterpart, e.g. a [Stiebler] option of the CP plugins): only their 'on' checks, run on our build."""
    pair.opts['fix_args'] = tuple(c.get('fix_args', ()))    # (t7emu.off_check: a known fix parameter)
    if c.get('ova') is not None:
        return _run_case(pair, c)
    pair.follow(c.get('follow', []))
    pair.opts['pops'] = dict(c.get('pops', {}))
    nva = pair.new.by_name[c['sym']]
    f = (None, None, nva, pair.new.extent(nva))
    return [('on (%s): %s' % (c['entry'], desc), bool(good), '') for desc, good in c['on'](pair, f)]


run_t7.run_case = run_case

if __name__ == '__main__':
    import glob, importlib
    part = os.environ.get('FIXB_PART')     # (one part only: t7cases_fixb_<FIXB_PART>.py, while the parts are written)
    for _m in sorted(glob.glob(os.path.join(HERE, 't7cases_fixb_*.py'))):     # (the other parts add to t7cases_fixb.CASES)
        if not part or _m.endswith('_%s.py' % part):
            importlib.import_module(os.path.splitext(os.path.basename(_m))[0])
    t7cases.CASES = t7cases_fixb.CASES
    sys.exit(run_t7.main())
