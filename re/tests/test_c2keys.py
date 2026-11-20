r"""c2keys.py (the commutative operand sort, codegen-recipes item 148): the keys read at c2's comparator obey the mapped
formula for every memory + optimizer-temp pair of PageTorpedo's CPageTorpedo::Action, and the function still has
sh3.exe's operand order there (the induction temp first).

Run: python -m pytest re/tests/test_c2keys.py   (pytest only; runs experiments/c2probe/c2keys.py,
which needs cl.exe / c2.dll 13.10.3077, with C2_SCR set to a temporary directory under E:\SH3\build)"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, '..', 'experiments', 'c2probe', 'c2keys.py')
TU = r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3\Pages\PageTorpedo.cpp'
MEM = re.compile(r'mem disp ([0-9a-f]+) w4 ([0-9a-f]+) base #(\d+)\(symkind (\d+) def 0\) key ([0-9a-f]{8})')
TMP = re.compile(r'k[12] #(\d+)\(symkind 3 def 0\) key ([0-9a-f]{8})')


def test_keys_follow_the_formula():
    # the mapped formula (codegen-recipes item 148) for every memory key (fold of the
    # displacement, w4 and the base temp number) and every optimizer-temp key (its temp
    # number << 6); then the tube loop's operand order
    scr = tempfile.mkdtemp(prefix='c2keys_', dir=r'E:\SH3\build')
    try:
        r = subprocess.run([sys.executable, TOOL, TU, '40de40'], capture_output=True, text=True,
                           env=dict(os.environ, C2_SCR=scr))
    finally:
        import shutil
        shutil.rmtree(scr, ignore_errors=True)
    assert r.returncode == 0, r.stderr[-500:]
    mems = temps = 0
    tube = []
    for line in r.stdout.splitlines():
        for half in line.split('  |  '):
            m = MEM.search(half)
            if m and m.group(4) == '3':
                disp, w4, n = int(m.group(1), 16), int(m.group(2), 16), int(m.group(3))
                fold = ((disp >> 16) ^ (disp & 0xffff))
                want = 0x10000 | ((fold + w4 - 0x24a + (((n << 6) & 0xffff) << 8)) & 0xffff)
                assert int(m.group(5), 16) == want, half
                mems += 1
                continue
            m = TMP.match(half.strip())
            if m:
                assert int(m.group(2), 16) == 0x10000 | ((int(m.group(1)) << 6) & 0xffff), half
                temps += 1
        m1, m2 = MEM.search(line), None
        if m1 and m1.group(1) == '0' and ' | ' in line:
            other = [h for h in line.split('  |  ') if not MEM.search(h)]
            m2 = TMP.match(other[0].strip()) if other else None
            if m2:
                tube.append((int(m1.group(5), 16), int(m2.group(2), 16)))
    assert mems > 10 and temps > 10
    # the tube loop's `[m_tubes] + i*0x38`: the induction temp's key is the larger one (sh3.exe's `[ebx+eax]`)
    assert any(t > m for m, t in tube)
