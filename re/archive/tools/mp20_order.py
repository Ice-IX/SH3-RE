"""Multiplayer.act (twentieth pass): cbp_order.py over every Multiplayer object, the nested GameService
project included (its build.json is one level above the .cpp files, so cbp_order's default TU glob finds
nothing there).

Usage: python re/tools/mp20_order.py [ROOT] [--show] [--tus A,B]
  ROOT  the Multiplayer project directory (default: the live tree; the mp20_tools scratch copy is
        E:\\SH3\\build\\mp20s\\Multiplayer).  --show lists each object's order (cbp_order --show).
"""
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import cbp_order  # noqa: E402

_compile_tu = cbp_order.sh3match.compile_tu


def _compile_tu_mkdir(cpp, proj, cfg, obj, *a, **k):
    # the nested TUs ('Source\\X') write their object into a subdirectory of cbp_order's temp dir
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    return _compile_tu(cpp, proj, cfg, obj, *a, **k)


cbp_order.sh3match.compile_tu = _compile_tu_mkdir

LIVE = r'E:\SH3\src\silenthunter_root\silenthunter3\src\Multiplayer'


def tus_of(proj, sub=''):
    return sorted(os.path.join(sub, os.path.splitext(os.path.basename(p))[0]) if sub else
                  os.path.splitext(os.path.basename(p))[0]
                  for p in glob.glob(os.path.join(proj, sub, '*.cpp'))
                  if not os.path.basename(p).lower().startswith(('placeholder', 'stdafx')))


def main(argv):
    show = '--show' in argv
    argv = [a for a in argv if a != '--show']
    only = None
    if '--tus' in argv:
        i = argv.index('--tus')
        only = set(argv[i + 1].split(','))
        del argv[i:i + 2]
    root = argv[0] if argv else LIVE
    tot = [0, 0, 0]
    for proj, sub in ((root, ''), (os.path.join(root, 'GameService'), 'Source')):
        tus = [t for t in tus_of(proj, sub) if only is None or os.path.basename(t) in only]
        if tus:
            r = cbp_order.score('multiplayer', proj, tus, 4, show)
            tot = [a + b for a, b in zip(tot, r)]
    print('ALL out %d of %d, miss %d' % tuple(tot))


if __name__ == '__main__':
    main(sys.argv[1:])
