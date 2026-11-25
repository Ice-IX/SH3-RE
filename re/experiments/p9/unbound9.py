"""unbound.py FNS.txt... --new OUR.act [--progress DIR]: the coverage check of P10's ranges.
(1) every original function start listed by re/tools/sim7_fns.py (FNS.txt: its output for a range) that no
    report of any SH3Sim TU binds (an annotation address), with its size and vftables;
(2) every function of our map in the P10 objects that no report binds by symbol (or alias) - e.g. a
    FITTED placeholder body that the original has at an unannotated address (the eight message
    Serialize placeholders P10 found)."""
import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
TUS = ('BoldsLauncher Cannon DCRack Hedgehog KGun Searchlight SubTorpedoSys Turret Bold Bomb DepthCharge Shell '
       'Torpedo LuTorpedo FaTorpedo AcousticTorpedo').split()     # (p9b copy of p10sim/unbound.py: the P9 TUs)


def main(argv):
    new = argv[argv.index('--new') + 1]
    prog = argv[argv.index('--progress') + 1] if '--progress' in argv else os.path.join(ROOT, 'progress')
    fns = [a for a in argv if a.endswith('.txt')]
    bound, syms = set(), set()
    for p in glob.glob(os.path.join(prog, 'sh3sim', '**', '*.ltcg.json'), recursive=True):
        for f in json.load(open(p))['functions']:
            bound.add(int(f['address'], 16))
            if f.get('symbol') and f['status'] != 'MISSING':
                syms.add(f['symbol'])
                syms.update(f.get('aliases') or [])
    print('== original function starts without an annotation')
    lines = []
    for fn in fns:
        lines += list(open(fn))
    if '--range' in argv:       # p9b: --range LO-HI[,LO-HI...]: sim7_fns.py's output for the ranges, no file
        import subprocess
        for r in argv[argv.index('--range') + 1].split(','):
            lo, hi = r.split('-')
            lines += subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'sim7_fns.py'), lo, hi],
                                    capture_output=True, text=True, check=True).stdout.splitlines()
    if True:
        for line in lines:
            p = line.split()
            if not p:
                continue
            try:
                va = int(p[0], 16)
            except ValueError:
                continue
            if va not in bound:
                print('  ' + line.rstrip())
    print('== our functions in the P10 objects that no report binds')
    for line in open(os.path.splitext(new)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 4 and p[-1][:-4] in TUS and p[-1].endswith('.obj') and ' f ' in line and p[1] not in syms:
            print('  %s %s %s' % (p[2], p[-1], p[1]))


if __name__ == '__main__':
    main(sys.argv[1:])
