r"""ccseq.py OUT IMAGE ORIGADDR...: the constant sequences (constcmp.py's, in instruction order) of the original and
of ours aligned with difflib, so a COUNT / VALUE flag shows where the extra or missing constant sits (address and
form on each side).  Triage helper for constcmp.py."""
import difflib
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402
import progress  # noqa: E402


def main(argv):
    out, image = argv[0], argv[1]
    tmp = tempfile.mkdtemp(prefix='eosBs_')
    try:
        img = C.Img(image, out, tmp)
        reps = {g['address'].lower(): (g, rep['tu']) for p, rep in progress.select_reports(image)
                for g in rep['functions']}
        for a in argv[2:]:
            f, tu = reps[a.lower()]
            names = [f['symbol']] + list(f.get('aliases') or [])
            rec = img.funceq.get(a.lower())
            if rec:
                names.insert(0, rec['symbol'])
            nva = img.our_va(names, tu)
            ova = int(a, 16)
            co, _ = img.cs(img.o, ova, img.o.extent(ova))
            cn, _ = img.cs(img.n, nva, img.n.extent(nva))
            so = [str(k) for _, kind, k, _ in co if kind != 'imm64']
            sn = [str(k) for _, kind, k, _ in cn if kind != 'imm64']
            lo = [(p, t) for p, kind, k, t in co if kind != 'imm64']
            ln = [(p, t) for p, kind, k, t in cn if kind != 'imm64']
            print('#### %s %s  original %08x / ours %08x' % (image, f['symbol'][:70], ova, nva))
            sm = difflib.SequenceMatcher(None, so, sn, autojunk=False)
            for op, i1, i2, j1, j2 in sm.get_opcodes():
                if op == 'equal':
                    print('   = %d equal (%s .. %s)' % (i2 - i1, so[i1], so[i2 - 1]))
                    continue
                for i in range(i1, i2):
                    print('   - orig %08x %s' % (ova + lo[i][0], lo[i][1]))
                for j in range(j1, j2):
                    print('   + ours %08x %s' % (nva + ln[j][0], ln[j][1]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
