"""Place function text into a TU's blank region so that marked lines land on given __LINE__s.

Usage: mission_mg_place.py <tu.cpp> <region-start-marker> <block.txt> [<block.txt> ...]
Each block may mark lines with a trailing `/*@N*/` (that line must end up on line N) and
contain `//@PAD` lines, where blank lines are inserted to reach the next marker.  The
blocks replace the blank lines that follow the line containing <region-start-marker>;
blank lines before the first marker of each block are taken from the region, and the
region must have enough blank lines left.  Markers/`//@PAD` lines are removed.
"""
import re
import sys

MARK = re.compile(r'\s*/\*@(\d+)\*/\s*$')


def main(argv):
    tu, marker, blocks = argv[0], argv[1], argv[2:]
    L = open(tu).read().split('\n')
    start = next(i for i, l in enumerate(L) if marker in l) + 1
    end = start
    while end < len(L) and L[end].strip() == '':
        end += 1
    blank = end - start
    out = []
    pos = start  # 0-based index of next output line in the final file
    for b in blocks:
        text = open(b).read().rstrip('\n').split('\n')
        # first marker decides the leading padding
        lines = []
        pending_pad = None
        for t in text:
            if t.strip() == '//@PAD':
                pending_pad = len(lines)
                continue
            lines.append(t)
        marks = [(k, int(MARK.search(l).group(1))) for k, l in enumerate(lines) if MARK.search(l)]
        lines = [MARK.sub('', l) for l in lines]
        pads = [k for k, t in enumerate([t for t in text]) if False]
        # recompute pad positions (index into lines) for each marker after the first
        pad_points = []
        idx = 0
        for t in text:
            if t.strip() == '//@PAD':
                pad_points.append(idx)
            else:
                idx += 1
        lead = 0
        if marks:
            lead = marks[0][1] - 1 - (pos + marks[0][0])
            if lead < 0:
                raise SystemExit('block %s: first marker line %d already passed (would be %d)' %
                                 (b, marks[0][1], pos + marks[0][0] + 1))
        out += [''] * lead
        pos += lead
        inserted = 0
        for (k, n), pp in zip(marks[1:], pad_points):
            need = n - 1 - (pos + k + inserted)
            if need < 0:
                raise SystemExit('block %s: marker %d unreachable (at %d)' % (b, n, pos + k + inserted + 1))
            lines[pp + inserted:pp + inserted] = [''] * need
            inserted += need
        out += lines + ['']
        pos += len(lines) + 1
    used = pos - start
    if used > blank:
        raise SystemExit('region too small: need %d, have %d blank lines' % (used, blank))
    L[start:end] = out + [''] * (blank - used)
    open(tu, 'w').write('\n'.join(L))


if __name__ == '__main__':
    main(sys.argv[1:])
