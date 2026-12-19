r"""The guarded heap's own tests (Modernization/GuardHeap.h, docs/modernization/STAGE3C_WORKPLAN.md section 12).

Usage: python run_guardheap.py [--vs2022 [--x64]]

Compiles test_guardheap.c for x64 with /DSH3_GUARD_HEAP and GuardHeap.h forced in (as run_all.py --guard-heap builds
the x64 tests) and runs each case: the contract (fill, alignment, _msize, realloc, calloc, strdup, CRT pointers,
reuse) must pass, and each kind of bug must be caught: an overrun past the block and a pointer followed out of new
or freed memory fault (access violation), an overrun into the slack, a double free and a write after free are
reported (exit status 98).  x64 only (the guard is x64 only): other runs SKIP.  Exit status 0 = passed.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import vs2022  # noqa: E402

AV = 0xC0000005
CASES = [('ok', 0), ('overrun', AV), ('slack', 98), ('double', 98), ('uaf_write', 98), ('uaf_read', AV),
         ('uninit', AV), ('truncate', AV), ('budget', 0)]


def main():
    if '--x64' not in sys.argv:
        print('guard heap: SKIP (x64 only)')
        return 0
    out = os.path.join(HERE, 'build', vs2022.build_name())
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'test_guardheap.exe')
    r = vs2022.run([vs2022.cl(), '/nologo', '/O2', '/MD', '/W3', '/DSH3_GUARD_HEAP', '/FI' + vs2022.GUARD_HEAP_H,
                    '/Fo' + out + '\\', '/Fe' + exe, os.path.join(HERE, 'test_guardheap.c')], out)
    if r.returncode:
        print(r.stdout + r.stderr)
        return 1
    bad = 0
    for case, want in CASES:
        r = subprocess.run([exe, case], capture_output=True, text=True, errors='replace', cwd=out, timeout=300)
        got = r.returncode & 0xffffffff
        ok = got == want
        bad += not ok
        msg = (r.stdout + r.stderr).strip().splitlines()
        print('%-10s %s  exit 0x%x (want 0x%x)  %s' % (case, 'ok  ' if ok else 'FAIL', got, want,
                                                       msg[-1] if msg else ''))
    print('guard heap: %d cases, %d failed' % (len(CASES), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
