r"""datacmp.py OUR\Kernel.dll: every named data item known on both sides (the original's names from the
re/progress reports and its exports, ours from our link map) compared over the smaller of the two extents
(an extent runs to the next named item, so a difference past an item's real size is a neighbour); relocated
dwords are compared by target name or, unnamed, by the first 16 bytes of the target.  kfinal 2026-11-20 (K6):
found TexFormats[18..20] in another order than the original (fixed in OTLENG_dx.CPP).  The original is read
only from a temporary copy, as data.
"""
import bisect
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
import build_kernel  # noqa: E402
import emucheck as E  # noqa: E402


def main(path):
    tmp = tempfile.mkdtemp(prefix='datacmp_')
    try:
        copy = os.path.join(tmp, 'Kernel.dll')
        shutil.copyfile(build_kernel.RECIPES['kernel']['original'], copy)
        o = E.Side('o', copy, image='kernel')
        n = E.Side('n', path, map_path=os.path.splitext(path)[0] + '.map')
        so = sorted(va for va in o.pe.names if not o.pe.is_code(va))
        sn = sorted(va for va in n.pe.names if not n.pe.is_code(va))

        def ext(lst, va):
            i = bisect.bisect_right(lst, va)
            return (lst[i] if i < len(lst) else va + 4) - va
        bad = cnt = 0
        for name, ova in sorted(o.by_name.items(), key=lambda x: x[1]):
            if o.pe.is_code(ova) or name not in n.by_name or name.startswith(('code:', 'imp:', '__imp')):
                continue
            nva = n.by_name[name]
            if n.pe.is_code(nva):
                continue
            size = min(ext(so, ova), ext(sn, nva), 0x4000)
            a, b = o.pe.read(ova, size), n.pe.read(nva, size)
            if a is None or b is None:
                continue
            cnt += 1
            diffs = []
            i = 0
            while i < size:
                if ova + i in o.pe.relocs or nva + i in n.pe.relocs:
                    ta, tb = int.from_bytes(a[i:i + 4], 'little'), int.from_bytes(b[i:i + 4], 'little')
                    if not (o.identity(ta) & n.identity(tb)) and o.pe.read(ta, 16) != n.pe.read(tb, 16):
                        diffs.append('+%x ptr' % i)
                    i += 4
                    continue
                if a[i] != b[i]:
                    diffs.append('+%x %02x/%02x' % (i, a[i], b[i]))
                i += 1
            if diffs:
                bad += 1
                print('%-50s %08x %08x extent %x: %s' % (name[:50], ova, nva, size, ', '.join(diffs[:6])))
        print('%d named data items compared, %d differ' % (cnt, bad))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1])
