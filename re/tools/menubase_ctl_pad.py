r"""Pad a source file with blank lines so that given lines land on target line numbers.

Usage: menubase_ctl_pad.py <file> <spec.txt>
spec.txt: one "<line number> <substring>" per line (in file order).  Existing runs of
blank lines directly before a matched line are first collapsed to one, then padded.
Reports targets that cannot be reached (line already past the target).
"""
import sys


def main(argv):
    path, spec = argv[0], argv[1]
    lines = open(path, encoding='latin1').read().split('\n')
    targets = []
    for l in open(spec):
        l = l.rstrip('\n')
        if l.strip() and not l.startswith('#'):
            n, sub = l.split(' ', 1)
            targets.append((int(n), sub))
    pos = 0
    bad = 0
    for tgt, sub in targets:
        idx = None
        for i in range(pos, len(lines)):
            if sub in lines[i]:
                idx = i
                break
        if idx is None:
            print('not found: %s' % sub)
            bad += 1
            continue
        # collapse padding blank lines before idx (keep one)
        j = idx
        while j - 1 > pos and lines[j - 1].strip() == '' and lines[j - 2].strip() == '':
            del lines[j - 1]
            j -= 1
        idx = j
        cur = idx + 1
        if cur > tgt:
            print('cannot reach line %d for %r (at %d)' % (tgt, sub, cur))
            bad += 1
        else:
            for _ in range(tgt - cur):
                lines.insert(idx, '')
            idx += tgt - cur
        pos = idx + 1
    open(path, 'w', encoding='latin1', newline='\n').write('\n'.join(lines))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
