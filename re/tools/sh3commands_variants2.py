"""Like sh3commands_variants.py but ignores NOSYM lines and picks the result line of <addr>.

Usage: sh3commands_variants.py <TU.cpp> <addr> <variants.txt>
variants.txt: blocks separated by lines '=====';  the first block is the exact
text to replace (must occur once in the TU), each further block a replacement.
For every variant the TU is rewritten, compiled and the function at <addr> is
matched (name-bound); the original text is restored afterwards.
"""
import os
import subprocess
import sys

TOOL = os.path.join(os.path.dirname(__file__), 'sh3commands_match.py')


def main(argv):
    cpp, addr, vfile = argv[0], argv[1], argv[2]
    blocks = open(vfile).read().split('\n=====\n')
    orig = open(cpp).read()
    old = blocks[0].strip('\n')
    assert orig.count(old) == 1, 'anchor text must occur exactly once'
    try:
        for k, new in enumerate(blocks[1:], 1):
            open(cpp, 'w').write(orig.replace(old, new.strip('\n')))
            r = subprocess.run([sys.executable, TOOL, cpp, '--only', addr], capture_output=True, text=True)
            line = [l for l in r.stdout.splitlines() if l.startswith(('MATCH', 'DIFF')) and ('%08x' % int(addr, 16)) in l]
            print('variant %d: %s' % (k, line[0] if line else (r.stdout + r.stderr)[-300:]))
    finally:
        open(cpp, 'w').write(orig)


if __name__ == '__main__':
    main(sys.argv[1:])
