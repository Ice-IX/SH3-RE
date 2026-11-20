r"""SH3Sim.act: list Ghidra's functions in an address range with size, the strings they
reference and their calls (TU-map helper, docs/sh3sim.md).

Usage: python re/tools/sim2_funcs.py <lo> <hi> [--calls]
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402

IMAGE = r'E:\SH3\vanilla\steam\SH3Sim.act'
EXPORT = r'E:\SH3\re\analysis\SH3Sim'


def load_functions():
    out = []
    for line in open(os.path.join(EXPORT, 'functions.jsonl')):
        f = json.loads(line)
        lo, hi = f['body'][0]
        out.append((int(f['entry'], 16), int(hi, 16) + 1 - int(lo, 16), f['name'], f.get('cc'), f.get('sig')))
    out.sort()
    return out


def load_strings():
    out = {}
    for line in open(os.path.join(EXPORT, 'data.tsv')):
        p = line.rstrip('\n').split('\t')
        if len(p) >= 4 and p[2] == 'string':
            out[int(p[0], 16)] = p[3]
    return out


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    calls = '--calls' in argv
    img = Image(IMAGE)
    strs = load_strings()
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for va, size, name, cc, sig in load_functions():
        if not lo <= va < hi:
            continue
        refs, cl = [], []
        for ins in md.disasm(img.read(va, size), va):
            for tok in ins.op_str.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
                if tok.startswith('0x'):
                    v = int(tok, 16)
                    if v in strs:
                        refs.append(strs[v][2:-9][:24])
                    elif ins.mnemonic == 'call':
                        cl.append('%x' % v)
        print('%08x %5x %-10s %s%s' % (va, size, (cc or '')[:10], ' '.join('"%s"' % r for r in refs[:4]),
                                     (' calls ' + ','.join(cl[:8])) if calls else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
