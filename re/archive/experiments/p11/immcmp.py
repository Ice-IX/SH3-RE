"""immcmp.py OUR.act: for every non-MATCH Sound.act function, the multiset of immediate operands (not image
addresses) in the original's code and ours; prints the functions whose immediates differ (a cheap static net
for wrong constants: flags, arguments, sizes; differences can also be compiler choices, read them)."""
import collections
import glob
import json
import re
import sys

import capstone
import pefile

md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)


def load(p):
    pe = pefile.PE(p)
    return pe.get_memory_mapped_image(), pe.OPTIONAL_HEADER.ImageBase


om, ob = load(r'E:\SH3\vanilla\steam\Sound.act')
nm, nb = load(sys.argv[1])
syms = {}
for line in open(sys.argv[1][:-4] + '.map', encoding='latin1'):
    m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s', line)
    if m:
        syms.setdefault(m.group(1), int(m.group(2), 16))


def imms(m, b, va, n):
    c = collections.Counter()
    for i in md.disasm(bytes(m[va - b:va - b + n]), va):
        if i.mnemonic in ('ret',) or i.mnemonic.startswith('j') or i.mnemonic == 'call':
            continue
        for x in re.findall(r'(?<![\w\[+-])(0x[0-9a-f]+|\d+)(?![\w\]])', i.op_str):
            v = int(x, 0)
            if 0x10000000 <= v < 0x10050000 or v < 0x10:
                continue
            if '[' in i.op_str and x in i.op_str.split('[')[1].split(']')[0]:
                continue            # a displacement
            c[v] += 1
    return c


for p in glob.glob(r'E:\SH3\re\progress\sound\**\*.json', recursive=True):
    for f in json.load(open(p))['functions']:
        if f['status'] == 'MATCH' or f['symbol'] not in syms:
            continue
        a, n = int(f['address'], 16), f['size']
        o, w = imms(om, ob, a, n), imms(nm, nb, syms[f['symbol']], n + 0x40)
        d1, d2 = o - w, w - o
        if d1:
            print('%s %s  original only: %s  ours only: %s' % (f['address'], f['symbol'][:50],
                  ' '.join('%#x' % k for k in sorted(d1)), ' '.join('%#x' % k for k in sorted(d2))))
