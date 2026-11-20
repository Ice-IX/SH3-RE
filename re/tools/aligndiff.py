r"""aligndiff.py SHOWFILE ADDR [CTX] [--all] [--strict]: aligned two-column diff of one function (ours | sh3.exe).

`sh3match.py TU.cpp --show > SHOWFILE` prints both listings side by side *positionally*, so one inserted
instruction marks everything behind it as different.  This tool re-aligns the two instruction lists with difflib
(displacements of `[esp+K]`, relocated addresses and branch targets normalised, so a pure frame-slot change does
not count) and prints only the hunks, CTX lines of context around each (default 2).

  --all     print every line (hunk lines are marked `*`)
  --strict  keep `[esp+K]` displacements in the comparison (frame differences count)

The last line is `<n> diff lines; ours <instructions> orig <instructions>`: a structural distance that, unlike the
byte-diff count of the report, does not grow when a frame slot moves.  ADDR is the address text of the report
line (e.g. 004c07a0).  Reading aid only: scoring stays with sh3match (fableC4 pass, 2026-11-15).
"""
import difflib
import re
import sys


def load(path, addr):
    """Parse the report block of ADDR from a --show file into two lists (ours, orig) of
    (offset, normalised instruction text)."""
    lines = open(path, encoding='latin1').read().split('\n')
    start = [i for i, l in enumerate(lines) if l.startswith(('DIFF', 'MATCH', 'STUB')) and addr in l][0]
    end = start + 1
    while end < len(lines) and not lines[end].startswith(('DIFF', 'MATCH', 'STUB')) and '.cpp:' not in lines[end]:
        end += 1
    ours, orig = [], []

    def clean(t):
        return t.strip().replace('dword ptr ', '').replace('byte ptr ', 'b ').replace('qword ptr ', 'qw ').replace('word ptr ', 'w ')
    for l in lines[start + 1:end]:
        m = re.match(r'^([0-9a-f]{4}) (\S+)\s+(.*?)\s*$', l[:60])
        if m:
            ours.append((m.group(1), clean(m.group(3))))
        m = re.search(r'([0-9a-f]{4}) (\S+)\s+(.*)$', l[60:])
        if m:
            orig.append((m.group(1), clean(m.group(3))))
    return ours, orig


def norm(t, strict):
    if not strict:
        t = re.sub(r'\[esp \+ 0x[0-9a-f]+\]', '[esp+K]', t)
    t = re.sub(r'0x[0-9a-f]{5,}', 'ADDR', t)
    t = re.sub(r'\[(0x[0-9a-f]+|0|ADDR)\]', '[ADDR]', t)                    # absolute operand (ours: section offset)
    t = re.sub(r'\[(e\w\w(\*\d)?) [+-] (0x[0-9a-f]+|ADDR)\]', lambda m: '[%s+D]' % m.group(1) if m.group(2) or m.group(3) == 'ADDR' else m.group(0), t)   # scaled index + table address
    t = re.sub(r'^(call|j\w+) (0x[0-9a-f]+|ADDR)', r'\1 T', t)
    t = re.sub(r'^(push|mov \S+,) 0$', r'\1 ADDR', t)
    return t


def main(argv):
    args = [a for a in argv if not a.startswith('--')]
    path, addr = args[0], args[1]
    ctx = int(args[2]) if len(args) > 2 else 2
    strict = '--strict' in argv
    ours, orig = load(path, addr)
    sm = difflib.SequenceMatcher(None, [norm(t, strict) for _, t in ours], [norm(t, strict) for _, t in orig], autojunk=False)
    out = []
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            out += [(' ', ours[i1 + k], orig[j1 + k]) for k in range(i2 - i1)]
        else:
            for k in range(max(i2 - i1, j2 - j1)):
                out.append(('*', ours[i1 + k] if i1 + k < i2 else ('', ''), orig[j1 + k] if j1 + k < j2 else ('', '')))
    keep = [i for i, o in enumerate(out) if o[0] == '*']
    shown = set(range(len(out))) if '--all' in argv else {j for i in keep for j in range(max(0, i - ctx), min(len(out), i + ctx + 1))}
    prev = None
    for j in sorted(shown):
        if prev is not None and j != prev + 1:
            print('   ...')
        mark, a, b = out[j]
        print('%s %4s %-44s | %4s %s' % (mark, a[0], a[1][:44], b[0], b[1]))
        prev = j
    print('%d diff lines; ours %d orig %d' % (len(keep), len(ours), len(orig)))


if __name__ == '__main__':
    main(sys.argv[1:])
