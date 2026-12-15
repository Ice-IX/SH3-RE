"""Relink EventCamera.act into a scratch directory and print the section/IAT/residue summary
(experiment aid; relink.py + cm_diff.py).

Usage: ec_relink.py <out dir>
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RE = os.path.dirname(HERE)


def main(argv):
    out = argv[0]
    p = subprocess.run([sys.executable, os.path.join(HERE, 'relink.py'), os.path.join(RE, 'layouts', 'eventcamera.py'),
                        '--out', out], capture_output=True, text=True)
    for line in (p.stdout + p.stderr).splitlines():
        if any(k in line.lower() for k in ('error', 'warning lnk', 'unresolved')):
            print(line)
    d = subprocess.run([sys.executable, os.path.join(HERE, 'cm_diff.py'), r'E:\SH3\vanilla\steam\EventCamera.act',
                        os.path.join(out, 'EventCamera.act')], capture_output=True, text=True).stdout
    for line in d.splitlines():
        if line.startswith(('size', '.', 'differing')) or 'IAT' in line:
            print(line)


if __name__ == '__main__':
    main(sys.argv[1:])
