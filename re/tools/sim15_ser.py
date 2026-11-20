r"""SH3Sim.act: condense Ghidra's decompilation of a Serialize function (the stream helpers inlined
everywhere) by collapsing every inlined stream access into one line.

An `if` on the stream's writing flag (+0x10) whose blocks (with the `else`) contain no call and
only tests of the stream is one inlined SimSer* call; it is printed as `SER <field>` (the field:
the source of the written value, or the target of the read; the number of byte stores is counted
but currently not printed).  Everything else is kept with its indentation.

Usage: python re/tools/sim15_ser.py <addr> [--stream param_1]
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DECOMP = os.path.join(os.path.dirname(HERE), 'analysis', 'SH3Sim', 'decomp')


def block_end(lines, i):
    """Index of the line closing the block opened at the end of lines[i]."""
    depth = 0
    for j in range(i, len(lines)):
        depth += lines[j].count('{') - lines[j].count('}')
        if depth == 0:
            return j
    return len(lines) - 1


def stream_flag_test(line, sp):
    return re.search(r'^\s*if \(\*\(char \*\)\((\(int\))?' + sp + r' \+ (0x10|4)\) [!=]= \'\\0\'\) \{$', line) or \
        re.search(r'^\s*if \(\(char\)' + sp + r'\[4\] [!=]= \'\\0\'\) \{$', line)


def collapse(lines, i, sp, stream):
    """(index of the block's last line, 'SER <field>') for the stream-flag if/else starting at
    lines[i], or None when the block is not one inlined stream access.  (The store count n is
    computed but not printed.)"""
    end = block_end(lines, i)
    if end + 1 < len(lines) and lines[end + 1].strip() == 'else {':
        end = block_end(lines, end + 1)
    body = lines[i:end + 1]
    if any('FUN_' in b or '(**(code' in b or 'while' in b for b in body):
        return None
    for b in body:
        s = b.strip()
        if s.startswith('if ') and stream not in s:
            return None
    field, nstores = None, 0
    for b in body:
        s = b.strip()
        m = re.match(r'^\w+ = \*\(\w+ \*\)\((.*)\);$', s)
        if m and stream not in m.group(1) and field is None:
            field = m.group(1)
        m = re.match(r'^(.*) = \(char\)\(\(u\w+\)\w+ >> 0x(18|38)\);$', s)
        if m and field is None and 'puVar' not in m.group(1) or (m and field is None and '[-' in m.group(1)):
            field = m.group(1)
    for b in body:
        if re.search(r'= \(char\)|= SUB\d1|= uStack|= local_\w+;$', b):
            nstores += 1
    return end, 'SER%s %s' % ('', field or '?')


def condense(text, stream):
    """The decompiled text with every collapsible stream access replaced by its summary line."""
    sp = re.escape(stream)
    lines = text.splitlines()
    out, i = [], 0
    while i < len(lines):
        line = lines[i]
        if stream_flag_test(line, sp):
            r = collapse(lines, i, sp, stream)
            if r:
                end, s = r
                out.append(re.match(r'^\s*', line).group(0) + s)
                i = end + 1
                continue
        out.append(line)
        i += 1
    # drop the bare labels / gotos left between collapsed blocks
    return [l for l in out if not re.match(r'^\s*(goto \w+;|\w+:)\s*$', l)]


def main(argv):
    stream = 'param_1'
    if '--stream' in argv:
        i = argv.index('--stream')
        stream = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    a = argv[0].lower().replace('0x', '')
    text = open(os.path.join(DECOMP, a + '.c')).read()
    for line in condense(text, stream):
        print(line)


if __name__ == '__main__':
    main(sys.argv[1:])
