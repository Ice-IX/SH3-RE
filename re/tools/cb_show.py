"""Run sh3match --show on a TU and print only the diff listings of the given functions (or every
DIFF when none is given), with only the differing lines plus N lines of context.

Usage: cb_show.py <TU.cpp> [addr ...] [--ctx N] [--all]
"""
import os
import subprocess
import sys


def main(argv):
    ctx = 2
    if '--ctx' in argv:
        i = argv.index('--ctx')
        ctx = int(argv[i + 1])
        del argv[i:i + 2]
    full = '--all' in argv
    argv = [a for a in argv if a != '--all']
    cpp, addrs = argv[0], [a.lower().replace('0x', '') for a in argv[1:]]
    here = os.path.dirname(os.path.abspath(__file__))
    p = subprocess.run([sys.executable, os.path.join(here, 'sh3match.py'), '--show', cpp],
                       capture_output=True, text=True)
    lines = (p.stdout + p.stderr).splitlines()
    blocks, cur = [], None
    for ln in lines:
        if ln.startswith('MATCH ') or ln.startswith('DIFF '):
            cur = [ln]
            blocks.append(cur)
        elif cur is not None:
            cur.append(ln)
    for b in blocks:
        head = b[0]
        if not head.startswith('DIFF'):
            continue
        addr = head.split()[1]
        if addrs and addr not in addrs:
            continue
        print(head)
        body = b[1:]
        if full:
            print('\n'.join(body))
            continue
        keep = set()
        for i, ln in enumerate(body):
            if '!=' in ln or ln.strip().startswith('<') or ln.strip().startswith('>') or ln.startswith('    reloc') or 'reloc' in ln:
                keep.update(range(max(0, i - ctx), min(len(body), i + ctx + 1)))
        last = -2
        for i in sorted(keep):
            if i != last + 1:
                print('   ...')
            print(body[i])
            last = i
    print(lines[-1] if lines else '')


if __name__ == '__main__':
    main(sys.argv[1:])
