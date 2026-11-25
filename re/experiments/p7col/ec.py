"""ec.py FUNC --new OUR\\SH3Collisions.act [emucheck options...]: emucheck.py --image sh3collisions with the
static pairs of pairs.py (regenerated next to NEW when the map is newer) added as --name options.  Every P7
evidence run goes through this wrapper (docs/dll-rebuild/P7.md "Harness")."""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.normpath(os.path.join(HERE, '..', '..', 'tools'))


def pair_args(new):
    mp = os.path.splitext(new)[0] + '.map'
    pf = os.path.splitext(new)[0] + '.pairs.txt'
    if not os.path.exists(pf) or os.path.getmtime(pf) < os.path.getmtime(mp):
        subprocess.run([sys.executable, os.path.join(HERE, 'pairs.py'), new, '--out', pf], check=True,
                       stdout=subprocess.DEVNULL)
    out = []
    for line in open(pf):
        line = line.split()
        if len(line) == 2:
            out += line
    return out


def map_addr(new, sym):
    """Our address of a map symbol (SYM or SYM+OFF)."""
    off = 0
    if '+' in sym:
        sym, o = sym.rsplit('+', 1)
        off = int(o, 0)
    for line in open(os.path.splitext(new)[0] + '.map', encoding='latin1'):
        p = line.split()
        if len(p) >= 3 and p[1] == sym and ':' in p[0]:
            return int(p[2], 16) + off
    raise SystemExit('ec.py: %s not in our map' % sym)


def main(argv):
    if argv[:1] == ['--argsfile']:      # (runcases.py: hand-made objects exceed the Windows command line)
        import json
        argv = json.load(open(argv[1])) + argv[2:]
    new = argv[argv.index('--new') + 1]
    # --mapname NAME=ORIGVA,OURSYM[+OFF]: --name with our address taken from the current map
    while '--mapname' in argv:
        i = argv.index('--mapname')
        n, v = argv[i + 1].split('=', 1)
        o, s = v.split(',', 1)
        argv = argv[:i] + ['--name', '%s=%s,%08x' % (n, o, map_addr(new, s))] + argv[i + 2:]
    # --followmap ORIGVA=OURSYM: --follow with our address taken from the current map
    while '--followmap' in argv:
        i = argv.index('--followmap')
        o, s = argv[i + 1].split('=', 1)
        argv = argv[:i] + ['--follow', '%s=%08x' % (o, map_addr(new, s))] + argv[i + 2:]
    cmd = [sys.executable, os.path.join(TOOLS, 'emucheck.py')] + argv
    if '--image' not in argv:
        cmd += ['--image', 'sh3collisions']
    if '--dlls' not in argv:       # build_dll.py puts our Kernel / property / ... builds in OUT\deps
        cmd += ['--dlls', os.path.join(os.path.dirname(os.path.abspath(new)), 'deps')]
    cmd += pair_args(new)
    sys.path.insert(0, TOOLS)          # emucheck in this process (no command-line length limit)
    import emucheck
    return emucheck.main(cmd[2:])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
