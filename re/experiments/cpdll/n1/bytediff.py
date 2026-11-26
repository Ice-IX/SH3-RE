r"""bytediff.py A_OUT B_OUT: the bytes of the original sections (.text, .rdata, .data) that differ between two
build_cp.py outputs, by the B map's containing symbol (package N1: the export table and the fillers'
targets must be the only differences)."""
import os
import sys

sys.path.insert(0, r'E:\SH3\re\tools')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_cp  # noqa: E402
import objcmp  # noqa: E402


def main(a_out, b_out):
    sa, _ = objcmp.sections(os.path.join(a_out, 'sh3.exe'))
    sb, _ = objcmp.sections(os.path.join(b_out, 'sh3.exe'))
    m = sorted((v, k) for k, (v, _) in build_cp.read_map(os.path.join(b_out, 'sh3.map')).items())
    for n in ('.text', '.rdata', '.data'):
        a, b = sa[n][2], sb[n][2]
        offs = [i for i in range(min(len(a), len(b))) if a[i] != b[i]]
        runs = []
        for o in offs:
            if runs and o <= runs[-1][1] + 4:
                runs[-1][1] = o
            else:
                runs.append([o, o])
        for s, e in runs:
            va = 0x400000 + sa[n][0] + s
            c = None
            for v, k in m:
                if v > va:
                    break
                c = (v, k)
            print('%-6s %#x..%#x %s+%#x: %s -> %s' % (n, va, va + e - s, c[1] if c else '?', va - c[0] if c else 0,
                                                     a[s:e + 1].hex(), b[s:e + 1].hex()))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
