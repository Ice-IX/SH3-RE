r"""SH3Sim.act: run ltcgmatch.py over layouts/sh3sim.py's LTCG_TUS (plus extra TUs given with
--add, inserted before SimRefs.cpp) and print the MATCH count per TU, compactly; with --tu X the
DIFF/STUB lines of X too, with --show X its full --show output into build/sim8_show.txt.

Usage: python re/tools/sim8_lm.py [--add A.cpp,B.cpp] [--tu X.cpp] [--show X.cpp]
Environment: SH3SIM_SRC (the SH3Sim project directory, default the live tree; e.g. a scratch copy).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)
SRC = os.environ.get('SH3SIM_SRC', r'E:\SH3\src\silenthunter_root\silenthunter3\src\SH3Sim')


# Object (link) order of the TU map (docs/sh3sim.md); SimRefs.cpp, the FITTED stand-in, last.
ORDER = ['Sim', 'Airplane', 'CostalDefense', 'Hydro', 'Ship', 'Submarine', 'BoldsLauncher', 'Cannon',
         'DCRack', 'Hedgehog', 'KGun', 'Searchlight', 'SubTorpedoSys', 'Turret', 'AIAirplane',
         'AICostalDefense', 'AIFight', 'AIHumanSub', 'AIShip', 'AIUnit', 'Bold', 'Bomb', 'DepthCharge',
         'Shell', 'Torpedo', 'LuTorpedo', 'FaTorpedo', 'AcousticTorpedo', 'SimNetEx', 'SimMessages', 'SimNet',
         'SimLabel', 'Extensible', 'Funnel', 'Sensor', 'SimUnit', 'SimRefs']


def tus(extra):
    src = open(os.path.join(RE, 'layouts', 'sh3sim.py')).read()
    m = re.search(r"LTCG_TUS = \[os.path.join\(SRC, t\) for t in \(([^)]*)\)\]", src)
    names = re.findall(r"'([^']+)'", m.group(1))
    for e in extra:
        if e not in names:
            names.append(e)
    return sorted(names, key=lambda n: ORDER.index(n[:-4]))


def main(argv):
    extra, tu, show = [], None, None
    if '--add' in argv:
        extra = argv[argv.index('--add') + 1].split(',')
    if '--tu' in argv:
        tu = argv[argv.index('--tu') + 1]
    if '--show' in argv:
        show = argv[argv.index('--show') + 1]
    args = [sys.executable, os.path.join(HERE, 'ltcgmatch.py')] + tus(extra)
    if show:
        args += ['--report-only', show, '--show']
    r = subprocess.run(args, cwd=SRC, capture_output=True, text=True)
    out = r.stdout + r.stderr
    if show:
        with open(r'E:\SH3\build\sim8_show.txt', 'w') as f:
            f.write(out)
    cur, total = None, 0
    summary = []
    for line in out.splitlines():
        if line.startswith('== '):
            cur = line.split('\\')[-1].strip()
        m = re.match(r'(\d+)/(\d+) MATCH', line)
        if m and cur:
            summary.append('%s %s/%s' % (cur.replace('.cpp', ''), m.group(1), m.group(2)))
            total += int(m.group(1))
        elif tu and cur == tu and (line.startswith('DIFF') or line.startswith('STUB') or line.startswith('MISSING')):
            print(line[:150])
        if 'error' in line.lower() and ('C2' in line or 'C3' in line or 'LNK' in line or 'fatal' in line):
            print(line[:200])
    print(' '.join(summary), '| total', total)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
