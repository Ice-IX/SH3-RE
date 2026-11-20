"""List function starts in a range: Ghidra entries plus 16-aligned starts after int3 padding.

Usage: mission_funcs.py <lo> <hi>
Prints: address, size (to next start, padding stripped), 'G' if Ghidra knows it.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from disasm import load_funcs  # noqa: E402
from image import Image  # noqa: E402

IMG = r'E:\SH3\vanilla\sh3.exe.vanilla'
EXP = r'E:\SH3\re\analysis\sh3exe'


def starts(lo, hi):
    """[(address, size without padding, known to Ghidra)] for every function start in [lo, hi)."""
    img = Image(IMG)
    g = {a for a in load_funcs(EXP) if lo <= a < hi}
    base = lo - 32
    code = img.read(base, hi - base)

    def is_text_ptr(x):
        v = int.from_bytes(code[x - base:x - base + 4], 'little')
        return 0x401000 <= v < 0x51d000

    def b(x):
        return code[x - base]

    def ends_function(x):
        """True if the code ending just before x (int3 padding skipped) ends in ret/jmp."""
        e = x
        while b(e - 1) == 0xcc and e > x - 16:
            e -= 1
        if b(e - 1) == 0xc3:
            return True
        if b(e - 3) == 0xc2 and b(e - 1) == 0x00:
            return True
        if b(e - 5) == 0xe9 or b(e - 6) == 0xff and b(e - 5) == 0x25:
            return True
        if b(e - 2) == 0xeb:
            return True
        return False

    s = set()
    for a in range(lo, hi, 16):
        if b(a) == 0xcc:
            continue
        run = 0
        while run < 16 and b(a - 1 - run) == 0xcc:
            run += 1
        e = a - run
        if run >= 4 or (run >= 1 or a in g) and ends_function(a):
            s.add(a)
        elif (run or a in g) and is_text_ptr(e - 4) and is_text_ptr(e - 8):
            s.add(a)   # previous function ends with a switch jump table
    out = []
    srt = sorted(s)
    for k, a in enumerate(srt):
        nxt = srt[k + 1] if k + 1 < len(srt) else hi
        e = nxt
        while e > a and b(e - 1) == 0xcc:
            e -= 1
        out.append((a, e - a, a in g))
    return out


def main(argv):
    lo, hi = int(argv[0], 16), int(argv[1], 16)
    for a, n, g in starts(lo, hi):
        print('%06x %5d %s' % (a, n, 'G' if g else '-'))


if __name__ == '__main__':
    main(sys.argv[1:])
