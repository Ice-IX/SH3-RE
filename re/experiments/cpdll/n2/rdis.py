"""rdis.py IMAGE VA_START VA_END: disassemble a VA range of a PE image (read-only analysis aid, N2)."""
import struct
import sys

import capstone


def load(path):
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    opt = struct.unpack_from('<H', d, pe + 20)[0]
    base = struct.unpack_from('<I', d, pe + 52)[0]
    secs = []
    for i in range(n):
        o = pe + 24 + opt + 40 * i
        vs, va, rs, raw = struct.unpack_from('<IIII', d, o + 8)
        secs.append((base + va, max(vs, rs), raw, rs))
    return d, base, secs


def read(img, va, k):
    d, base, secs = img
    for s, sz, raw, rs in secs:
        if s <= va < s + sz:
            off = va - s
            b = d[raw + off: raw + min(off + k, rs)]
            return b + b'\0' * (k - len(b))
    raise ValueError(hex(va))


def main():
    img = load(sys.argv[1])
    a, b = int(sys.argv[2], 16), int(sys.argv[3], 16)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for ins in md.disasm(read(img, a, b - a), a):
        print('%08x  %-20s %s %s' % (ins.address, ins.bytes.hex(), ins.mnemonic, ins.op_str))


if __name__ == '__main__':
    main()
