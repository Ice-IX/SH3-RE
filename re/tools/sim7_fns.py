r"""SH3Sim.act: every function start in an address range, from all evidence at once (Ghidra's
entries, int3-padding boundaries, direct call targets, .rdata dwords such as vftable slots), with
the size up to the next start, the number of direct callers, and the vftables that hold it.

Usage: python re/tools/sim7_fns.py <lo> <hi> [--callers]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from image import Image  # noqa: E402
import sim2_funcs  # noqa: E402

TEXT = (0x10001000, 0x1003168e)
RDATA = (0x100332cc, 0x10039ad8)


def scan(img):
    """All function starts of .text with their evidence (Ghidra, padding, call targets, pointers)."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    code = img.read(TEXT[0], TEXT[1] - TEXT[0])
    starts = set(f[0] for f in sim2_funcs.load_functions() if TEXT[0] <= f[0] < TEXT[1])
    starts.add(TEXT[0])
    # int3 padding boundaries
    i = 0
    while i < len(code):
        if code[i] == 0xCC:
            j = i
            while j < len(code) and code[j] == 0xCC:
                j += 1
            if (TEXT[0] + j) % 16 == 0 and j < len(code):
                starts.add(TEXT[0] + j)
            i = j
        else:
            i += 1
    # direct call targets
    callers = {}
    for k in range(len(code) - 5):
        if code[k] == 0xE8:
            t = TEXT[0] + k + 5 + struct.unpack_from('<i', code, k + 1)[0]
            if TEXT[0] <= t < TEXT[1]:
                callers.setdefault(t, []).append(TEXT[0] + k)
    # keep only call targets that are confirmed by a decode from a known start
    seen = set()
    for s in sorted(starts):
        for ins in md.disasm(code[s - TEXT[0]:s - TEXT[0] + 0x2000], s):
            if ins.bytes[0] == 0xCC:
                break
            if ins.mnemonic == 'call' and ins.op_str.startswith('0x'):
                t = int(ins.op_str, 16)
                if TEXT[0] <= t < TEXT[1]:
                    seen.add(t)
                    callers.setdefault(('ok', t), []).append(ins.address)
    starts |= seen
    # .rdata dwords into .text
    vft = {}
    rd = img.read(RDATA[0], RDATA[1] - RDATA[0])
    for k in range(0, len(rd) - 3, 4):
        v = struct.unpack_from('<I', rd, k)[0]
        if TEXT[0] <= v < TEXT[1]:
            vft.setdefault(v, []).append(RDATA[0] + k)
            starts.add(v)
    return sorted(starts), callers, vft


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    img = Image(sim2_funcs.IMAGE)
    starts, callers, vft = scan(img)
    names = {f[0]: f[2] for f in sim2_funcs.load_functions()}
    for i, s in enumerate(starts):
        if not lo <= s < hi:
            continue
        end = starts[i + 1] if i + 1 < len(starts) else TEXT[1]
        # trim trailing int3
        body = img.read(s, end - s)
        n = len(body.rstrip(b'\xcc'))
        cl = callers.get(('ok', s), [])
        line = '%08x %5x  callers=%-3d %s' % (s, n, len(cl), ' '.join('vft@%x' % v for v in vft.get(s, [])[:3]))
        if '--callers' in argv and cl:
            line += '  from ' + ','.join('%x' % c for c in cl[:8])
        print(line)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
