"""Multiplayer.act (twenty-sixth pass): the mp15 work tools on the scratch
E:\\SH3\\build\\mp26s\\pad_silent_hunter3_src_mp26\\Multiplayer (the live project path's length, 58 characters)
with temp E:\\SH3\\build\\tmp_mp26 (matching experiment; sets TEMP/TMP to it for the sub-tool).

Usage: python re/tools/mp26_tools.py work|all|var|src ARGS..
  work ARGS   as mp15_work.py (init, reroot, run TU [ADDR..], push FILE.., clean)
  all  ARGS   as mp15_all.py (sh3match every scratch TU against the live reports)
  var  ARGS   as mp15_var.py (MP15_SHOW=1 shows the listing)
  src  ARGS   as mp15_src.py (--scratch for the scratch copy)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

SCRATCH = r'E:\SH3\build\mp26s\pad_silent_hunter3_src_mp26\Multiplayer'
TMP = r'E:\SH3\build\tmp_mp26'


def main(argv):
    os.makedirs(TMP, exist_ok=True)
    os.environ['TEMP'] = os.environ['TMP'] = TMP
    kind, rest = argv[0], argv[1:]
    if kind == 'work':
        import mp9_work as m
    elif kind == 'all':
        import mp15_all as m
    elif kind == 'var':
        import mp15_var as m
    elif kind == 'src':
        import mp15_src as m
    else:
        sys.exit(__doc__)
    m.SCRATCH = SCRATCH
    m.TMP = TMP
    sys.argv = [kind] + rest
    r = m.main(rest)
    return r or 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
