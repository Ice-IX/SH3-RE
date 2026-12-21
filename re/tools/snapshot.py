"""Commit a snapshot of the tracked source tree (this checkout, local git) if anything changed.

    python re/tools/snapshot.py [--loop MINUTES]

A changed file that is now empty or mostly NUL bytes (a crash mid-write) is never staged, so
a corrupted file cannot overwrite its last good version; it is reported instead and can be
restored with `git checkout -- <path>`.  .gitignore decides what is tracked (sources only).

Project housekeeping (crash protection for the working tree), not part of the build pipeline.
"""
import argparse
import os
import subprocess
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
TRAILER = 'Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>'


def git(*args):
    return subprocess.run(['git', '-C', ROOT] + list(args), capture_output=True, text=True)


def corrupted(path):
    p = os.path.join(ROOT, path)
    try:
        b = open(p, 'rb').read()
    except OSError:
        return False                # deleted: a real change, let git record it
    return not b or b.count(b'\0') > len(b) // 4


def snapshot():
    """Stage everything, unstage corrupted files, commit if anything is left; git's exit code."""
    git('add', '-A')
    staged = [l for l in git('diff', '--cached', '--name-only').stdout.splitlines() if l]
    bad = [p for p in staged if corrupted(p)]
    for p in bad:
        git('reset', '-q', '--', p)
        print('SKIPPED (empty or NUL-filled, restore with git checkout -- %s)' % p)
    if not [p for p in staged if p not in bad]:
        return 0
    msg = 'Snapshot %s\n\n%s\n' % (time.strftime('%Y-%m-%d %H:%M'), TRAILER)
    r = subprocess.run(['git', '-C', ROOT, 'commit', '-q', '-F', '-'], input=msg, text=True,
                       capture_output=True)
    print(r.stdout + r.stderr if r.returncode else 'committed %d files' % (len(staged) - len(bad)))
    return r.returncode


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--loop', type=float, help='repeat every N minutes')
    a = ap.parse_args(argv)
    while True:
        snapshot()
        if not a.loop:
            return 0
        sys.stdout.flush()
        time.sleep(a.loop * 60)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
