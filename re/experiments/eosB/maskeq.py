r"""maskeq.py OUT IMAGE ORIGADDR...: is the record's function the same instruction stream on both sides once
addresses are masked?  Each instruction is compared as text with in-function branch targets replaced by their
offset from the function start and every other image address (data, calls, tables) by ADDR.  Prints, per
function, the instruction counts and the number / first lines of differing instructions (difflib).  A function
that is instruction-identical under this mask takes every path the same way on both sides as long as the data
it addresses is the same (datacmp's / callcheck's business), so its unreached jccs need no further review than
that (EOS1_eosB.md, fork C)."""
import difflib
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import constcmp as C  # noqa: E402
import progress  # noqa: E402


def listing(side, va, end):
    code = side.pe.read(va, end - va) or b''
    out = []
    for ins in C.MD.disasm(code, va):
        if ins.mnemonic == 'int3':
            break
        t = '%s %s' % (ins.mnemonic, ins.op_str)

        def sub(m):
            a = int(m.group(0), 16)
            return 'L+%x' % (a - va) if va <= a < end else 'ADDR'
        out.append(re.sub(r'0x1[0-9a-f]{7}', sub, t))
    return out


def main(argv):
    out, image = argv[0], argv[1]
    tmp = tempfile.mkdtemp(prefix='eosBme_')
    try:
        img = C.Img(image, out, tmp)
        reps = {g['address'].lower(): (g, rep['tu']) for p, rep in progress.select_reports(image)
                for g in rep['functions']}
        for a in argv[2:]:
            g, tu = reps.get(a.lower(), ({}, None))
            rec = img.funceq.get(a.lower(), {})
            names = [x for x in [rec.get('symbol'), g.get('symbol')] + list(g.get('aliases') or []) if x]
            nva = img.our_va(names, tu)
            ova = int(a, 16)
            lo = listing(img.o, ova, img.o.extent(ova))
            ln = listing(img.n, nva, img.n.extent(nva)) if nva else []
            sm = difflib.SequenceMatcher(None, lo, ln, autojunk=False)
            nd = sum(max(i2 - i1, j2 - j1) for op, i1, i2, j1, j2 in sm.get_opcodes() if op != 'equal')
            print('%s %s %-55s orig %d / ours %d instructions, %d differ%s' % (
                image, a, (names[0] if names else '?')[:55], len(lo), len(ln), nd,
                '  IDENTICAL (masked)' if nd == 0 else ''))
            if os.environ.get('MASKEQ_SHOW') and nd:
                for op, i1, i2, j1, j2 in sm.get_opcodes():
                    if op == 'equal':
                        continue
                    print('   @%d: orig %s | ours %s' % (i1, ' ; '.join(lo[i1:i2])[:200], ' ; '.join(ln[j1:j2])[:200]))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == '__main__':
    main(sys.argv[1:])
