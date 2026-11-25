r"""dis2.py ORIG NEW ORIGVA[:SIZE] [NEWSYM-or-VA[:SIZE]]: disassemble a function of the original image and of our
build (by our map's symbol for the same report address), side by side (orig first, then ours)."""
import json
import os
import re
import sys
import glob
import capstone
import pefile

RE = r'E:\SH3\re'


def load(path):
    pe = pefile.PE(path, fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    return pe, base


def read(pe, base, va, n):
    return pe.get_data(va - base, n)


def mapsyms(mp):
    out = {}
    for line in open(mp, errors='replace'):
        m = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
        if m:
            out.setdefault(int(m.group(2), 16), m.group(1))
    return out


def report(addr):
    for f in glob.glob(os.path.join(RE, 'progress', 'envsim', '**', '*.json'), recursive=True):
        for x in json.load(open(f))['functions']:
            if int(x['address'], 16) == addr:
                return x
    return None


def dis(pe, base, va, size, names):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for i in md.disasm(read(pe, base, va, size), va):
        s = '%s %s' % (i.mnemonic, i.op_str)
        for m in re.findall(r'0x[0-9a-f]{7,8}', s):
            n = names.get(int(m, 16))
            if n and not n.startswith('__real@'):
                s += '  ; ' + n[:60]
        m = re.search(r'(qword|dword) ptr \[(0x[0-9a-f]{7,8})\]', s)
        if m and 'call' not in s and 'jmp' not in s:
            try:
                import struct
                a = int(m.group(2), 16)
                if m.group(1) == 'qword':
                    s += '  ; =%.17g' % struct.unpack('<d', read(pe, base, a, 8))[0]
                elif s.startswith('f'):
                    s += '  ; =%.9g' % struct.unpack('<f', read(pe, base, a, 4))[0]
            except Exception:
                pass
        out.append('%08x  %s' % (i.address, s))
        if i.mnemonic == 'int3':
            break
    return out


def main(a):
    orig, new = a[0], a[1]
    ova, _, osz = a[2].partition(':')
    ova = int(ova, 16)
    rep = report(ova)
    osz = int(osz, 0) if osz else (rep['size'] if rep else 0x200)
    nsyms = mapsyms(os.path.splitext(new)[0] + '.map')
    byname = {v: k for k, v in nsyms.items()}
    if len(a) > 3:
        s, _, nsz = a[3].partition(':')
        nva = byname.get(s) or int(s, 16)
    else:
        nva = byname[rep['symbol']]
        nsz = ''
    nsz = int(nsz, 0) if nsz else osz + 0x80
    pe1, b1 = load(orig)
    pe2, b2 = load(new)
    L = dis(pe1, b1, ova, osz, {})
    R = dis(pe2, b2, nva, nsz, nsyms)
    print('== ORIGINAL %08x %s (%d bytes)   |   OURS %08x' % (ova, rep['symbol'] if rep else '', osz, nva))
    for k in range(max(len(L), len(R))):
        l = L[k] if k < len(L) else ''
        r = R[k] if k < len(R) else ''
        print('%-58s| %s' % (l[:58], r[:90]))


if __name__ == '__main__':
    main(sys.argv[1:])
