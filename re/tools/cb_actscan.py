"""Address map of an .act for a blob layout (tools/cb_actblob.py): prints the own-code end / import
thunk run, the CRT functions referenced from outside the CRT (with the names known from their
bytes), .text$yc/$yd (from .CRT$XCU and the atexit pushes), the .CRT$XCU slots, the CRT scope
tables in .rdata and the security cookie in .data.  Check the output against the disassembly.

Usage: cb_actscan.py <image>
"""
import struct
import sys

import capstone
import pefile

# first bytes of the msvcrt.lib (VC7.1) static functions a plugin calls
CRT_SIGS = {
    bytes.fromhex('558bec83ec2083e4f0'): '__ftol2',
    bytes.fromhex('ff742404e8'): '_atexit',
    bytes.fromhex('833d'): None,
}


def main(argv):
    pe = pefile.PE(argv[0])
    base = pe.OPTIONAL_HEADER.ImageBase
    m = pe.get_memory_mapped_image()
    text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
    tlo, thi = base + text.VirtualAddress, base + text.VirtualAddress + text.Misc_VirtualSize
    iat_lo = base + pe.OPTIONAL_HEADER.DATA_DIRECTORY[12].VirtualAddress
    iat_hi = iat_lo + pe.OPTIONAL_HEADER.DATA_DIRECTORY[12].Size
    # thunk runs: jmp [IAT]
    runs, a = [], tlo
    while a < thi - 6:
        o = a - base
        if m[o] == 0xFF and m[o + 1] == 0x25 and iat_lo <= struct.unpack_from('<I', m, o + 2)[0] < iat_hi:
            s = a
            while m[a - base] == 0xFF and m[a - base + 1] == 0x25:
                a += 6
            runs.append((s, a))
        else:
            a += 1
    print('thunk runs:', ', '.join('%#x-%#x (%d)' % (s, e, (e - s) // 6) for s, e in runs))
    # .CRT$XCU and the atexit targets
    data = [s for s in pe.sections if s.Name.startswith(b'.data')][0]
    dlo = base + data.VirtualAddress
    ptrs = []
    for k in range(0, 0x200, 4):
        v = struct.unpack_from('<I', m, dlo - base + k)[0]
        ptrs.append(v)
    print('.data head:', ' '.join('%x' % v for v in ptrs[:48]))
    xcu = [v for v in ptrs[:80] if tlo <= v < thi]
    if xcu:
        yc = min(xcu)
        print('.text$yc starts %#x (min .CRT$XCU target)' % yc)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        pushes = []
        for ins in md.disasm(bytes(m[yc - base:thi - base]), yc):
            if ins.mnemonic == 'push' and ins.op_str.startswith('0x'):
                v = int(ins.op_str, 16)
                if yc < v < thi:
                    pushes.append(v)
        if pushes:
            print('.text$yd starts %#x (min atexit target), .text ends %#x' % (min(pushes), thi))
    # CRT scope tables in .rdata (ff ff ff ff, filter, handler)
    rd = [s for s in pe.sections if s.Name.startswith(b'.rdata')][0]
    rlo = base + rd.VirtualAddress
    for k in range(0, rd.Misc_VirtualSize - 12, 4):
        if struct.unpack_from('<I', m, rlo - base + k)[0] == 0xFFFFFFFF:
            f, h = struct.unpack_from('<II', m, rlo - base + k + 4)
            if tlo <= f < thi and tlo <= h < thi:
                print('scope table at %#x (filter %#x handler %#x)' % (rlo + k, f, h))
    k = bytes(m[dlo - base:dlo - base + data.Misc_VirtualSize]).find(struct.pack('<I', 0xBB40E64E))
    print('__security_cookie at %#x' % (dlo + k) if k >= 0 else 'no cookie')
    lc = pe.OPTIONAL_HEADER.DATA_DIRECTORY[10]
    print('load config %#x, import dir %#x, export dir %#x' % (
        base + lc.VirtualAddress if lc.Size else 0, base + pe.OPTIONAL_HEADER.DATA_DIRECTORY[1].VirtualAddress,
        base + pe.OPTIONAL_HEADER.DATA_DIRECTORY[0].VirtualAddress))


if __name__ == '__main__':
    main(sys.argv[1:])
