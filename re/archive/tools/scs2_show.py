"""sh3match --show of one function of a TU (scratch copy or live), only the differing lines with context.

    python re/tools/scs2_show.py TU.cpp ADDR [ADDR ...] [-C N] [--all]

Reports go to E:\\SH3\\build\\tmp_scs2\\rep, or to $SCS_REP_DIR (re/progress is not touched).
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REP = os.environ.get('SCS_REP_DIR', r'E:\SH3\build\tmp_scs2\rep')   # SCS_REP_DIR: a private report dir


def main(argv):
    ctx = 2
    if '-C' in argv:
        i = argv.index('-C')
        ctx = int(argv[i + 1])
        del argv[i:i + 2]
    full = '--all' in argv
    argv = [a for a in argv if a != '--all']
    cpp, addrs = argv[0], [a.lower().replace('0x', '') for a in argv[1:]]
    os.makedirs(REP, exist_ok=True)
    env = dict(os.environ, SH3MATCH_REPORT_DIR=REP)
    out = subprocess.run([sys.executable, os.path.join(HERE, 'sh3match.py'), cpp, '--show'],
                         capture_output=True, text=True, env=env).stdout.splitlines()
    blocks, cur = {}, None
    for ln in out:
        if ln[:5] in ('MATCH', 'DIFF ', 'STUB ', 'CONST', 'MISSI') or ln.startswith('..') or 'annotated functions' in ln:
            cur = ln.split()[1] if len(ln.split()) > 1 else None
            blocks[cur] = [ln]
        elif cur:
            blocks[cur].append(ln)
    for a in addrs:
        b = blocks.get(a)
        if not b:
            print('%s: not found' % a)
            continue
        print(b[0])
        body = b[1:]
        keep = set()
        for i, ln in enumerate(body):
            if '!=' in ln or full:
                keep.update(range(max(0, i - ctx), min(len(body), i + ctx + 1)))
        last = -2
        for i in sorted(keep):
            if i != last + 1:
                print('  ...')
            print(body[i])
            last = i
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
