r"""run_t7_fixa.py: T7 emulator tests of the category A stability fixes of round 2's slice "fix_a" (COL, SIM, MP,
KRN, K-*, GD, GE, GC, GW-*, A2-SIM, A2-MP, A3-COL, A3-KES; docs/modernization/TEST_PLAN.md section 8).

The cases are in t7cases_fixa.py; the method and the checks are run_t7.py's (off = 1.4b with Enabled=0, Enabled=1 on
normal inputs = 1.4b, the trigger input from the FIX_STATUS row: no crash and the documented fallback).

Usage: python run_t7_fixa.py [--img DIR] [--exe SH3EXE] [--only NAME,...] [--vs2022] [--jobs N (default 3)]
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

def _by_name(pair, c):
    """The case with its own_reads entries given by our symbol, (name, size) or (name, offset, size), turned into
    our address ranges: our images' layout follows the build path, so our-only addresses are never written as
    numbers."""
    rs = c.get('own_reads')
    if not rs or not any(isinstance(r[0], str) for r in rs):
        return c
    out = []
    for r in rs:
        if isinstance(r[0], str):
            name, off, size = (r[0], 0, r[1]) if len(r) == 2 else r
            a = pair.new.by_name[name] + off
            r = (a, a + size)
        out.append(r)
    return {**c, 'own_reads': out}


def _isolated(run_case):
    """run_case with emucheck's module tables (INTRINSICS, RET_OF, ALIASES, SILENT, ...) and scalar settings
    restored after every case, so that a case's stand-ins never reach the next one (the dicts / lists / sets are
    restored in place: other modules hold references to them)."""
    import emucheck

    def snap():
        out = {}
        for k, v in vars(emucheck).items():
            if k.startswith('__') or callable(v) or isinstance(v, type(emucheck)):
                continue
            if isinstance(v, dict):
                out[k] = ('d', v, dict(v))
            elif isinstance(v, list):
                out[k] = ('l', v, list(v))
            elif isinstance(v, set):
                out[k] = ('s', v, set(v))
            elif isinstance(v, (int, float, str, bool)) or v is None:
                out[k] = ('v', None, v)
        return out

    def restore(s):
        for k, (kind, obj, val) in s.items():
            if kind == 'd':
                obj.clear()
                obj.update(val)
                setattr(emucheck, k, obj)
            elif kind == 'l':
                obj[:] = val
                setattr(emucheck, k, obj)
            elif kind == 's':
                obj.clear()
                obj.update(val)
                setattr(emucheck, k, obj)
            else:
                setattr(emucheck, k, val)

    def wrapped(pair, c):
        s = snap()
        try:
            return run_case(pair, _by_name(pair, c))
        finally:
            restore(s)
    return wrapped


if __name__ == '__main__':
    run_t7.run_case = _isolated(run_t7.run_case)
    t7cases.CASES = t7cases_fixa.CASES
    run_t7.JOBS = 3         # (_isolated: no case depends on the ones before it, so workers can split the list)
    sys.exit(run_t7.main())
