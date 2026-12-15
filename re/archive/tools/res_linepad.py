"""Place source lines on attested __LINE__ numbers (EnvSim / SH3Collisions from-source work).

    python re/tools/res_linepad.py FILE

Every line of FILE ending in the marker `//@@L<n>` must land on line n: `//` filler lines are
inserted directly before it (and the marker is removed).  Fails if a marked line already sits
below its target (remove code or move the block up).  Lines starting with `//@@FILL` (the filler
left by an earlier run) are dropped first, so the tool can be rerun after edits; the result uses
plain `//` filler lines.
"""
import re
import sys

MARK = re.compile(r'\s*//@@L(\d+)\s*$')


def pad(lines):
    """Insert '//' lines so every marked line lands on its line number (marker removed)."""
    out = []
    for ln in lines:
        m = MARK.search(ln)
        if m:
            want = int(m.group(1))
            have = len(out) + 1
            if have > want:
                raise SystemExit('line for %d is at %d: %s' % (want, have, ln.strip()))
            out += ['//\n'] * (want - have)
            ln = ln[:m.start()] + '\n'
        out.append(ln)
    return out


def main(argv):
    path = argv[0]
    with open(path, newline='') as f:
        lines = f.readlines()
    lines = [l for l in lines if not l.startswith('//@@FILL')]
    out = pad(lines)
    with open(path, 'w', newline='') as f:
        f.writelines(out)


if __name__ == '__main__':
    main(sys.argv[1:])
