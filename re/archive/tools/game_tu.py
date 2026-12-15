"""TU-boundary reconnaissance for static-library piece A (0x4d68f0-0x50ecb4) of sh3.exe.

Usage: game_tu.py <a.asm> <cmd>
  funcs   : one line per function: addr size flags | rdata refs | data | bss | calls-out-of-fn
  vtables : vtables in piece-A .rdata (runs of pointers into code)
  strings : strings in piece-A .rdata in address order, with first referencing function
  xcu     : .CRT$XCU entries
  eh      : .xdata$x FuncInfo -> handler stub -> owning function
a.asm is the output of sh3commands_dis.py 4d68f0 50ecb4.
"""
import os
import re
import struct
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(__file__))
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
CODE = (0x4d68f0, 0x50ecb4)
RDATA = (0x52d5f1, 0x531e94)
DATA = (0x541c74, 0x541d48)
BSS = (0x5fd920, 0x6307b8)
XCU = (0x53b250, 0x53b278)
XDATA = (0x5339d8, 0x533bf4)
TEXTX = (0x51a210, 0x51a250)
YC = (0x51b990, 0x51bb80)
YD = (0x51ce60, 0x51cee0)

HDR = re.compile(r'^==== ([0-9a-f]{8}) \((\d+)\)')
INS = re.compile(r'^  ([0-9a-f]{8})  [0-9a-f]+\s+(\S+)\s*(.*)$')
HEX = re.compile(r'0x([0-9a-f]{5,8})\b')


def parse(path):
    """{function start: {'size', 'ins': [(va, mnemonic, operands)]}} from a sh3commands_dis listing."""
    funcs = {}
    cur = None
    for line in open(path, encoding='latin1'):
        m = HDR.match(line)
        if m:
            cur = int(m.group(1), 16)
            funcs[cur] = {'size': int(m.group(2)), 'ins': []}
            continue
        m = INS.match(line)
        if m and cur is not None:
            funcs[cur]['ins'].append((int(m.group(1), 16), m.group(2), m.group(3)))
    return funcs


def inr(a, r):
    return r[0] <= a < r[1]


def refs(f):
    """Addresses one function refers to, by kind ('r' .rdata, 'd' .data, 'b' .bss, 'c' code,
    'x' .text$x, 'o' other), and its flags (EH frame, GS, cookie)."""
    out = defaultdict(set)
    flags = set()
    for a, mn, ops in f['ins']:
        body = ops.split(';')[0]
        if 'fs:[0]' in body:
            flags.add('EH')
        if '0x51a03b' in body:
            flags.add('GS')
        if '0x543b00' in body:
            flags.add('cookie')
        for h in HEX.findall(body):
            v = int(h, 16)
            if inr(v, RDATA):
                out['r'].add(v)
            elif inr(v, DATA):
                out['d'].add(v)
            elif inr(v, BSS):
                out['b'].add(v)
            elif inr(v, CODE) and mn in ('call', 'jmp', 'push', 'mov'):
                out['c'].add(v)
            elif inr(v, TEXTX):
                out['x'].add(v)
            elif 0x52d000 <= v < 0x6400000 and not (0x51d000 <= v < 0x51e000):
                out['o'].add(v)
    return out, flags


def cstr(img, va):
    b = img.read(va, 200)
    n = b.find(b'\0')
    s = b[:n] if n >= 0 else b
    if len(s) >= 3 and all(32 <= c < 127 or c in (9, 10, 13) for c in s):
        return s.decode('latin1')
    return None


def main(argv):
    funcs = parse(argv[0])
    cmd = argv[1]
    img = Image(IMG)
    starts = sorted(funcs)
    R = {a: refs(funcs[a]) for a in starts}
    if cmd == 'funcs':
        for a in starts:
            r, fl = R[a]
            own = set(range(a, a + funcs[a]['size']))
            calls = sorted(c for c in r['c'] if c not in own)

            def fmt(s):
                return ','.join('%x' % v for v in sorted(s))
            print('%08x %5d %-8s r[%s] d[%s] b[%s] c[%s] x[%s] o[%s]' % (
                a, funcs[a]['size'], '+'.join(sorted(fl)), fmt(r['r']), fmt(r['d']), fmt(r['b']),
                fmt(calls), fmt(r['x']), fmt(r['o'])))
    elif cmd == 'vtables':
        a = RDATA[0] & ~3
        while a < RDATA[1]:
            v = struct.unpack('<I', img.read(a, 4))[0]
            if inr(v, CODE) or (0x401000 <= v < 0x51a300 and v in funcs):
                run = []
                b = a
                while True:
                    w = struct.unpack('<I', img.read(b, 4))[0]
                    if 0x401000 <= w < 0x51d000:
                        run.append(w)
                        b += 4
                    else:
                        break
                prev = struct.unpack('<I', img.read(a - 4, 4))[0]
                print('%08x n=%-3d col=%08x  %s' % (a, len(run), prev, ' '.join('%x' % w for w in run)))
                a = b
            else:
                a += 4
    elif cmd == 'strings':
        first = {}
        for f in starts:
            for v in R[f][0]['r']:
                first.setdefault(v, f)
        a = RDATA[0]
        while a < RDATA[1]:
            s = cstr(img, a)
            if s is not None:
                print('%08x %s %r' % (a, ('%08x' % first[a]) if a in first else '--------', s[:70]))
                a += len(s) + 1
            else:
                a += 1
    elif cmd == 'rrefs':
        # every referenced rdata address, sorted, with referencing functions
        who = defaultdict(set)
        for f in starts:
            for v in R[f][0]['r']:
                who[v].add(f)
        for v in sorted(who):
            s = cstr(img, v)
            print('%08x %-40s %s' % (v, ' '.join('%x' % f for f in sorted(who[v]))[:40], repr(s[:40]) if s else ''))
    elif cmd == 'drefs':
        who = defaultdict(set)
        for f in starts:
            for k in ('d', 'b'):
                for v in R[f][0][k]:
                    who[v].add(f)
        for v in sorted(who):
            print('%08x %s' % (v, ' '.join('%x' % f for f in sorted(who[v]))))
    elif cmd == 'xcu':
        for a in range(XCU[0], XCU[1], 4):
            print('%08x -> %08x' % (a, struct.unpack('<I', img.read(a, 4))[0]))
    elif cmd == 'eh':
        for f in starts:
            if R[f][0]['x']:
                print('%08x -> %s' % (f, ' '.join('%x' % v for v in R[f][0]['x'])))


if __name__ == '__main__':
    main(sys.argv[1:])
