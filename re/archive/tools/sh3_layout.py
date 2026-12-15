"""sh3_layout.py -- regenerate a `// <layout>` ... `// </layout>` member block.

Usage: python sh3_layout.py header.h [--add "+0x5ec MenuItem* m_5ec[3]" ...] [--end 0x370c]

Parses the member lines of the block (`TYPE NAME[dims]...;  // +0xOFF`), drops the
`char _pad_...` lines, adds the --add members, sorts by offset and re-inserts explicit
`char _pad_XXX[N];` padding.  Scalar sizes: pointers/int/float/unsigned 4, bool/char 1,
short 2, double 8; other types need `--size Type=N`.  --end gives the end offset of the class
(default: keep the end of the existing block, computed from its last line).
"""
import re
import sys

SIZES = {'int': 4, 'float': 4, 'unsigned': 4, 'unsigned int': 4, 'bool': 1, 'char': 1,
         'unsigned char': 1, 'short': 2, 'unsigned short': 2, 'double': 8, 'long': 4}

LINE = re.compile(r'^\s*(?P<type>(?:unsigned\s+\w+|[A-Za-z_][\w:]*)\s*\**)\s*(?P<name>\w+)'
                  r'(?P<dims>(?:\[[^\]]+\])*)\s*;\s*//\s*\+0x(?P<off>[0-9a-fA-F]+)(?P<rest>.*)$')


def tsize(t):
    t = t.strip()
    if t.endswith('*'):
        return 4
    t = ' '.join(t.split())
    if t in SIZES:
        return SIZES[t]
    raise SystemExit('unknown size of type %r (use --size)' % t)


def dimprod(d):
    n = 1
    for x in re.findall(r'\[([^\]]+)\]', d):
        n *= int(x, 0)
    return n


def main():
    args = sys.argv[1:]
    path = args.pop(0)
    adds, end = [], None
    while args:
        a = args.pop(0)
        if a == '--add':
            adds.append(args.pop(0))
        elif a == '--end':
            end = int(args.pop(0), 0)
        elif a == '--size':
            k, v = args.pop(0).split('=')
            SIZES[k] = int(v, 0)
    src = open(path).read()
    m = re.search(r'(    // <layout>\n)(.*?)(    // </layout>\n)', src, re.S)
    body = m.group(2).splitlines()
    members = []
    last_end = 0
    for ln in body:
        pm = re.match(r'^\s*char _pad_([0-9a-f]+)\[(0x[0-9a-fA-F]+|\d+)\];', ln)
        if pm:
            last_end = max(last_end, int(pm.group(1), 16) + int(pm.group(2), 0))
            continue
        lm = LINE.match(ln)
        if not lm:
            raise SystemExit('cannot parse: ' + ln)
        off = int(lm.group('off'), 16)
        sz = tsize(lm.group('type')) * dimprod(lm.group('dims'))
        last_end = max(last_end, off + sz)
        members.append((off, sz, lm.group('type').strip(), lm.group('name'), lm.group('dims'),
                        lm.group('rest')))
    for a in adds:
        am = re.match(r'^\+0x([0-9a-fA-F]+)\s+(.+?)\s*(\w+)((?:\[[^\]]+\])*)\s*(//.*)?$', a)
        if not am:
            raise SystemExit('bad --add ' + a)
        off = int(am.group(1), 16)
        t = am.group(2)
        sz = tsize(t) * dimprod(am.group(4))
        rest = ('  ' + am.group(5)) if am.group(5) else ''
        members.append((off, sz, t, am.group(3), am.group(4), rest))
    if end is None:
        end = last_end
    members.sort()
    out = []
    pos = members[0][0] if members else end
    for off, sz, t, name, dims, rest in members:
        if off < pos:
            raise SystemExit('overlap at +0x%x (%s)' % (off, name))
        if off > pos:
            out.append('    char _pad_%x[0x%x];' % (pos, off - pos))
        decl = '    %s %s%s;' % (t, name, dims)
        out.append('%-48s// +0x%x%s' % (decl, off, rest.rstrip()))
        pos = off + sz
    if end > pos:
        out.append('    char _pad_%x[0x%x];' % (pos, end - pos))
    elif end < pos:
        raise SystemExit('members run past the end 0x%x' % end)
    src = src[:m.start(2)] + '\n'.join(out) + '\n' + src[m.end(2):]
    open(path, 'w').write(src)


if __name__ == '__main__':
    main()
