"""Real function starts in a code range (cl 13.10 /O2: 16-aligned, preceded by int3 padding).

Usage: sh3_funcstarts.py START END
Candidates: 16-aligned addresses that are Ghidra entries, call/jump targets, or code
pointers stored in .rdata/.data, and that are preceded by an int3 byte (or are the range
start).  Ghidra entries that are not 16-aligned (chunks, GWX patch entry points) are
dropped.  Prints start, end (next start), size, and the source of the evidence.
"""
import json
import struct
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
from image import Image

AN = r'E:\SH3\re\analysis\sh3exe'
IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'


def starts(lo, hi):
    """Function starts in [lo, hi) with their evidence (see the module docstring)."""
    img = Image(IMG)
    code = img.read(lo - 16, hi - lo + 16)

    def b(a):
        return code[a - lo + 16]
    cand = {}
    for l in open(AN + r'\functions.jsonl'):
        f = json.loads(l)
        e = int(f['entry'], 16)
        if lo <= e < hi:
            cand.setdefault(e, set()).add('g')
    for l in open(AN + r'\refs.tsv'):
        p = l.split('\t')
        try:
            d = int(p[1], 16)
        except ValueError:
            continue
        if lo <= d < hi and 'CALL' in p[2]:
            cand.setdefault(d, set()).add('c')
        elif lo <= d < hi and p[2] == 'DATA':
            try:
                src = int(p[0], 16)
                op = img.read(src, 1)[0]
            except Exception:
                continue
            if op == 0x68 or 0xb8 <= op <= 0xbf or op == 0xc7:   # push/mov imm: a function pointer
                cand.setdefault(d, set()).add('d')
    for sec in ('.rdata', '.data'):
        name, va, vsz, raw, rsz = img.section(sec)
        data = img.raw[raw:raw + min(vsz, rsz)]
        for off in range(0, len(data) - 3, 4):
            v = struct.unpack_from('<I', data, off)[0]
            if lo <= v < hi:
                cand.setdefault(v, set()).add('p')
    out = []
    for a in sorted(cand):
        if a % 16:
            continue
        if a != lo and b(a - 1) != 0xcc:
            # function ending flush at a 16-byte boundary: accept only with strong evidence
            strong = 'p' in cand[a] or 'c' in cand[a]
            after_ret = b(a - 1) == 0xc3 or b(a - 3) == 0xc2
            if not strong and not (('g' in cand[a] or 'd' in cand[a]) and after_ret):
                continue
        out.append((a, ''.join(sorted(cand[a]))))
    return out


def main():
    lo = int(sys.argv[1], 16)
    hi = int(sys.argv[2], 16)
    s = starts(lo, hi)
    for i, (a, ev) in enumerate(s):
        e = s[i + 1][0] if i + 1 < len(s) else hi
        print('%x %x %5d %s' % (a, e, e - a, ev))


if __name__ == '__main__':
    main()
