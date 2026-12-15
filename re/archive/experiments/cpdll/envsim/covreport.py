r"""covreport.py LOG DLL SIDE RANGE...: per-jcc branch coverage of code ranges of one side, from a branch-edge log of
re/experiments/kbool/sitecustomize.py (BRANCHCOV_LOG / BRANCHCOV_ORIG / BRANCHCOV_NEW set for the emulation runs).
SIDE is orig or new (the log's two sides); RANGE is LO-HI (hex) or, for our build, a map symbol (to its first int3
padding).  The DLL is read as data only.  A conditional jump counts as "both" when both its taken and its
fall-through edges were executed."""
import json
import re
import sys

import capstone
import pefile


def main(log, dll, side, ranges):
    edges = set()
    for line in open(log):
        line = line.strip()
        if line:
            edges.update(tuple(e) for e in json.loads(line)['edges'].get(side, ()))
    pe = pefile.PE(dll, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    syms = {}
    mp = dll[:dll.rfind('.')] + '.map'
    try:
        for ln in open(mp, errors='replace'):
            m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', ln)
            if m:
                syms.setdefault(m.group(1), int(m.group(2), 16))
    except OSError:
        pass
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    tot = {'both': 0, 'taken': 0, 'fall': 0, 'none': 0}
    for r in ranges:
        if '-' in r and not r.startswith('?'):
            lo, hi = (int(x, 16) for x in r.split('-'))
            name = r
        else:
            lo, hi, name = syms[r], syms[r] + 0x400, r
        out = []
        for i in md.disasm(pe.get_data(lo - base, hi - lo), lo):
            if i.mnemonic == 'int3' and name == r and not ('-' in r and not r.startswith('?')):
                break
            if i.mnemonic.startswith('j') and i.mnemonic != 'jmp':
                e = i.address + i.size
                tgt = int(i.op_str, 16)
                t, f = (e, tgt) in edges, (e, e) in edges
                c = 'both' if t and f else 'taken' if t else 'fall' if f else 'none'
                tot[c] += 1
                if c != 'both':
                    out.append('    %-5s %08x %s %s' % (c, i.address, i.mnemonic, i.op_str))
        print('%s %s' % (side, name))
        print('\n'.join(out) if out else '    every jcc both ways')
    print('total: %(both)d both, %(taken)d only taken, %(fall)d only fall-through, %(none)d not reached' % tot)


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:])
