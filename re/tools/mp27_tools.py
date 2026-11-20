"""Multiplayer.act (twenty-seventh pass): the mp15 work tools on the scratch
E:\\SH3\\build\\mp27\\pad_silent_hunter3_src_mp27x\\Multiplayer (the live project path's length, 58 characters)
with temp E:\\SH3\\build\\mp27\\tmp.

Usage: python re/tools/mp27_tools.py work|all|var|src ARGS..
  work ARGS   as mp15_work.py (init, reroot, run TU [ADDR..], push FILE.., clean)
  all  ARGS   as mp15_all.py (sh3match every scratch TU against the live reports)
  var  ARGS   as mp15_var.py (MP15_SHOW=1 shows the listing)
  src  ARGS   as mp15_src.py (--scratch for the scratch copy)
Environment: MP27_SCRATCH and MP27_TMP override the scratch project and temp directories.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

# MP27_SCRATCH / MP27_TMP select a helper's own copy (keep the 58-character project path)
SCRATCH = os.environ.get('MP27_SCRATCH', r'E:\SH3\build\mp27\pad_silent_hunter3_src_mp27x\Multiplayer')
TMP = os.environ.get('MP27_TMP', r'E:\SH3\build\mp27\tmp')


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
