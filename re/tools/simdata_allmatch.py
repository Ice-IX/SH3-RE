"""Run sh3match on every SimData TU (and optionally the client spot checks) and print counts.

  simdata_allmatch.py [--client]

--client also runs the Mission/MissionEngine spot-check TUs and check_imports.py.
TUs run in parallel (sh3match uses per-process object paths).
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = r'E:\SH3\src\silenthunter_root\silenthunter3\src'
SIMDATA = ['MissionObjects', 'Sides', 'Equipment', 'Mission', 'UnitNames', 'OrdnanceUnit', 'Platforms',
           'RandomUnits', 'UnitsRoster', 'SimData', 'StdAfx', 'Units']
CLIENT = [r'Mission\MisUnitsConfig.cpp', r'Mission\MisNet.cpp', r'Mission\MissionGenerator.cpp',
          r'Mission\MisEvTrigObj.cpp', r'Mission\MisFight.cpp', r'MissionEngine\MissionEngine.cpp']


def run(path):
    p = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), path], capture_output=True, text=True)
    m = re.search(r'(\d+)/(\d+) annotated', p.stdout)
    if m:
        return '%s/%s' % m.groups()
    return 'ERROR ' + (p.stdout + p.stderr)[-600:]


def main(argv):
    paths = [os.path.join(SRC, 'SimData', t + '.cpp') for t in SIMDATA]
    if '--client' in argv:
        paths += [os.path.join(SRC, c) for c in CLIENT]
    with ThreadPoolExecutor(8) as ex:
        res = list(ex.map(run, paths))
    for p, r in zip(paths, res):
        print('%-40s %s' % (os.path.relpath(p, SRC), r))
    if '--client' in argv:
        p = subprocess.run([sys.executable, os.path.join(HERE, 'check_imports.py')], capture_output=True, text=True)
        print('check_imports:', ' | '.join(l for l in p.stdout.splitlines() if re.search(r'\d+/\d+', l))[-400:])


if __name__ == '__main__':
    main(sys.argv[1:])
